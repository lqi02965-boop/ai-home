#include "esp8266.h"
#include "mqtt.h"
#include "delay.h"
#include "uart.h"
#include "config.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#if NET_ENABLE   /* 整个网络层按编译开关裁剪:NET_ENABLE=0 时零 RAM/Flash 占用 */

/* ============================================================
 * ESP8266 网络层(AT+CIPSEND=<len> API 模式,兼容 AT 固件 1.x)
 * 移植自植保项目实跑代码(F407/USART3),本版适配 F103C8T6/USART1:
 *   - 串口:USART3(PB10/11) → USART1(PA9/PA10,APB2)
 *   - GPIO: F4 复用模型 → F1 AF_PP / IN_FLOATING
 *   - 中断:USART1_IRQHandler(直接覆盖启动文件弱符号)
 *   - 日志:printf 改 net_log(vsnprintf + 调试串口),不依赖重定向
 *   - 下行接口:Net_GetCommand(灯专用解析)→ Net_GetDownlink(通用载荷指针)
 *   - 主题由 config.h 统一配置,当前适配华为云 IoTDA 系统主题
 *
 * ★ 云端命令收不到的根因与修法(植保实测定位,移植时保留):
 *   AT 回显与下行报文分缓冲;判据用"距最后字节空闲 >120ms";
 *   CIPSEND 后先清 recv_buf 只认 "SEND OK";按 MQTT PUBLISH 结构定位载荷。
 * ============================================================ */

#define RECV_BUF_SIZE 512      /* AT 回显文本缓冲 */
#define IPD_BUF_SIZE  512      /* 下行 MQTT 报文缓冲 */
#define DOWN_BUF_SIZE 512      /* 交付给上层的载荷副本(防中断覆盖) */

extern volatile uint32_t g_sys_ms;      /* main.c 的毫秒计数(SysTick) */

static char     recv_buf[RECV_BUF_SIZE];
static volatile uint16_t recv_cnt = 0;

static uint8_t  ipd_buf[IPD_BUF_SIZE];
static volatile uint16_t ipd_len = 0;
static volatile uint32_t ipd_last_ms = 0;

static char     down_buf[DOWN_BUF_SIZE];    /* 载荷副本(0x00→'.' 文本化,NUL 结尾) */
static char     down_request_id[65];        /* IoTDA 命令主题里的 request_id */

/* 统计量(排查丢字节用) */
static volatile uint32_t rx_total = 0, ore_total = 0, ipd_total = 0;

/* +IPD 抽取状态机(在中断里跑) */
static uint8_t  ipd_st = 0;             /* 0=找"+IPD,"  1=读长度  2=抄载荷 */
static uint8_t  ipd_tok_i = 0;
static uint16_t ipd_need = 0, ipd_cur = 0;
static const char ipd_tok[] = "+IPD,";

/* ---------------- 日志:vsnprintf 到栈缓冲后走调试串口 ---------------- */
static void net_log(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    uart2_send(buf);
}

/* ---------------- USART1 发送 ---------------- */
static void net_send_str(const char *s)
{
    while (*s)
    {
        USART_SendData(USART1, (uint8_t)*s++);
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    }
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);
}

static void net_send_bytes(const uint8_t *buf, uint16_t len)
{
    while (len--)
    {
        USART_SendData(USART1, *buf++);
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    }
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);
}

static void recv_clear(void)
{
    recv_cnt = 0;
    recv_buf[0] = '\0';
}

static void recv_end(void)
{
    uint16_t n = recv_cnt < RECV_BUF_SIZE ? recv_cnt : RECV_BUF_SIZE - 1;
    recv_buf[n] = '\0';
}

/* 清空下行报文缓冲(调用前需已关 RXNE 中断,或确认当前不在收包中) */
static void ipd_clear(void)
{
    ipd_len = 0;
    ipd_st = 0;
    ipd_tok_i = 0;
    ipd_need = 0;
    ipd_cur = 0;
}

/* 下行缓冲里是否存在连续两字节(用于 CONNACK 20 02 / SUBACK 90 03) */
static uint8_t ipd_contains(uint8_t a, uint8_t b)
{
    uint16_t i;
    uint8_t  hit = 0;
    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
    for (i = 0; i + 1 < ipd_len; i++)
    {
        if (ipd_buf[i] == a && ipd_buf[i + 1] == b) { hit = 1; break; }
    }
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    return hit;
}

/* 发 AT 指令并轮询等待应答含 expect;超时打印原始应答 */
static uint8_t net_cmd(const char *cmd, const char *expect, uint16_t timeout_10ms)
{
    uint16_t t;
    recv_clear();
    net_send_str(cmd);
    for (t = 0; t < timeout_10ms; t++)
    {
        delay_ms(10);
        recv_end();
        if (expect[0] == '\0')
        {
            if (recv_cnt > 0) { recv_clear(); return 0; }   /* 仅需延时/冲刷的场合 */
            continue;
        }
        if (strstr(recv_buf, expect) != NULL)
        {
            recv_clear();
            return 0;
        }
    }
    recv_end();
    net_log("[AT-FAIL] %.20s | len=%u resp:%.60s\r\n", cmd, recv_cnt, recv_buf);
    return 1;
}

/* ---------------- USART1 中断(覆盖启动文件弱符号) ---------------- */
void USART1_IRQHandler(void)
{
    uint8_t b, consumed = 0;

    if (USART_GetFlagStatus(USART1, USART_FLAG_ORE) != RESET)
    {
        USART_ReceiveData(USART1);      /* 读 SR+DR 清 ORE, 否则从此收不到 */
        ore_total++;
        return;
    }
    if (USART_GetITStatus(USART1, USART_IT_RXNE) == RESET)
        return;

    b = (uint8_t)USART_ReceiveData(USART1);
    rx_total++;

    /* ---- 状态机: 从字节流里剥出 +IPD,<len>:<data> ---- */
    switch (ipd_st)
    {
    case 0:     /* 匹配 "+IPD," */
        if (b == (uint8_t)ipd_tok[ipd_tok_i])
        {
            consumed = 1;
            if (++ipd_tok_i >= 5) { ipd_st = 1; ipd_tok_i = 0; ipd_need = 0; }
        }
        else if (b == '+')
        {
            ipd_tok_i = 1;
            consumed = 1;
        }
        else
        {
            ipd_tok_i = 0;
        }
        break;

    case 1:     /* 读长度直到 ':' */
        consumed = 1;
        if (b >= '0' && b <= '9')
        {
            ipd_need = (uint16_t)(ipd_need * 10 + (b - '0'));
            if (ipd_need > IPD_BUF_SIZE - 1) ipd_need = IPD_BUF_SIZE - 1;
        }
        else if (b == ':')
        {
            ipd_st = 2;
            ipd_cur = 0;
        }
        else
        {
            ipd_st = 0;                     /* 异常, 重新找 */
            ipd_tok_i = 0;
        }
        break;

    case 2:     /* 抄载荷 */
        consumed = 1;
        if (ipd_len < IPD_BUF_SIZE - 1)
        {
            ipd_buf[ipd_len++] = b;
            ipd_last_ms = g_sys_ms;
        }
        if (++ipd_cur >= ipd_need)
        {
            ipd_st = 0;
            ipd_tok_i = 0;
            ipd_total++;
        }
        break;
    }

    /* 非 +IPD 的字节才进 AT 文本缓冲(避免下行报文污染 "OK" 判定) */
    if (!consumed && recv_cnt < RECV_BUF_SIZE - 1)
        recv_buf[recv_cnt++] = (char)b;
}

/* TCP 连云 (可重入) */
static uint8_t net_tcp_connect(void)
{
    char cmd[128];
    uint8_t retry = 0;

    snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%u\r\n",
             MQTT_BROKER, MQTT_PORT);

    for (;;)
    {
        uint16_t t;
        uint8_t  ok = 0;

        recv_clear();
        net_send_str(cmd);
        for (t = 0; t < 500; t++)               /* 5s */
        {
            delay_ms(10);
            recv_end();
            if (strstr(recv_buf, "CONNECT") != NULL && strstr(recv_buf, "OK") != NULL)
            {
                ok = 1;
                break;
            }
            if (strstr(recv_buf, "FAIL") != NULL || strstr(recv_buf, "ERROR") != NULL ||
                strstr(recv_buf, "CLOSED") != NULL || strstr(recv_buf, "busy") != NULL)
                break;
        }
        if (ok)
        {
            net_log("[net] tcp OK\r\n");
            return 0;
        }
        if (strstr(recv_buf, "ALREADY CONNECTED") != NULL)
        {
            net_cmd("AT+CIPCLOSE\r\n", "", 50);
            delay_ms(300);
            continue;
        }
        net_log("[net] tcp retry %u (%.40s)\r\n", ++retry, recv_buf);
        delay_ms(1000);
    }
}

/* API 模式发送一个 MQTT 报文: CIPSEND=<len> -> '>' -> 数据 -> "SEND OK"
 * 只清 AT 文本缓冲, 不动 ipd_buf(下行命令可能在发送期间到达) */
static uint8_t net_mqtt_send(const uint8_t *pkt, uint16_t len)
{
    char hdr[24];
    uint8_t retry = 0;

    snprintf(hdr, sizeof(hdr), "AT+CIPSEND=%u\r\n", len);

    for (;;)
    {
        uint16_t t;
        uint8_t  got = 0;

        /* --- 1. 等 '>' 提示符 --- */
        recv_clear();
        net_send_str(hdr);
        for (t = 0; t < 300; t++)               /* 3s (busy 时放宽) */
        {
            delay_ms(10);
            recv_end();
            if (strchr(recv_buf, '>') != NULL) { got = 1; break; }
            if (strstr(recv_buf, "busy") != NULL) break;
            if (strstr(recv_buf, "ERROR") != NULL || strstr(recv_buf, "CLOSED") != NULL) break;
        }
        if (!got)
        {
            net_log("[mqtt-tx] no '>' len=%u resp:%.40s\r\n", len, recv_buf);
            if (++retry >= 5)
                return 1;
            delay_ms(300);                      /* ESP 忙, 缓一下再试 */
            continue;
        }

        /* --- 2. 发数据, 然后清掉 CIPSEND 阶段的 "OK"/">" 残留 ---
         *    否则下面的 strstr(.."OK") 会被上一条 CIPSEND 的 OK 命中,
         *    提前返回"成功", ESP 还在发送中就被下一条 CIPSEND 撞成 busy s... */
        net_send_bytes(pkt, len);
        recv_clear();

        /* --- 3. 等 "SEND OK" --- */
        for (t = 0; t < 300; t++)
        {
            delay_ms(10);
            recv_end();
            if (strstr(recv_buf, "SEND OK") != NULL)
                return 0;
            if (strstr(recv_buf, "ERROR") != NULL || strstr(recv_buf, "CLOSED") != NULL) break;
        }
        net_log("[mqtt-tx] no SEND OK, len=%u resp:%.40s\r\n", len, recv_buf);
        if (++retry >= 3)
            return 1;
        delay_ms(300);
    }
}

/* ---------------- USART1 硬件初始化(F103C8T6: PA9 TX / PA10 RX) ---------------- */
static void usart1_init(uint32_t baud)
{
    GPIO_InitTypeDef  g;
    USART_InitTypeDef u;
    NVIC_InitTypeDef  n;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    g.GPIO_Pin   = GPIO_Pin_9;              /* PA9 TX:复用推挽 */
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &g);

    g.GPIO_Pin   = GPIO_Pin_10;             /* PA10 RX:浮空输入(对端 ESP 强驱动) */
    g.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &g);

    u.USART_BaudRate            = baud;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &u);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);

    n.NVIC_IRQChannel = USART1_IRQn;
    n.NVIC_IRQChannelPreemptionPriority = 2;
    n.NVIC_IRQChannelSubPriority = 1;
    n.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&n);

    delay_ms(500);
}

/* MQTT 登录: 发 CONNECT 后 3s 内等 CONNACK(20 02)
 * 返回0=成功; 1=发送失败; 2=无应答(调用方应重连TCP再重登) */
static uint8_t net_mqtt_login(void)
{
    uint8_t pkt[256];
    uint16_t len = MQTT_BuildConnect(pkt);
    uint16_t t;

    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
    ipd_clear();
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

    if (net_mqtt_send(pkt, len) != 0)
        return 1;
    for (t = 0; t < 300; t++)
    {
        delay_ms(10);
        if (ipd_contains(0x20, 0x02))
            return 0;
    }
    return 2;
}

void Net_Init(const char *ssid, const char *pass)
{
    char cmd[128];
    uint8_t retry;

    usart1_init(115200);
    net_log("[net] init esp8266...\r\n");

    /* 0. ★ 兜底恢复:ESP 可能卡在"等 CIPSEND 数据"的半途状态
     *    场景:上一次运行中刚发完 AT+CIPSEND=<len>、还没发完数据,STM32 就被复位了。
     *    此时 ESP 仍在等那 len 个字节,会把随后发的 AT 指令当业务数据全部吞掉,
     *    表现就是 len=0、一条 AT 都不回。对策:先灌无害的空命令(\r\n)把计数走完。 */
    {
        int i;
        for (i = 0; i < 128; i++)          /* 128 × "\r\n" = 256 字节 */
        {
            net_send_str("\r\n");
            if ((i & 15) == 0) delay_ms(10);
        }
        delay_ms(200);
        recv_clear();
    }

    /* 1. AT 握手 */
    retry = 0;
    while (net_cmd("AT\r\n", "OK", 20) && ++retry < 20)
    {
        net_log("[net] waiting esp8266...\r\n");
        delay_ms(500);
    }

    /* 2. 重启 + 基础配置 */
    net_cmd("AT+RST\r\n", "", 30);
    delay_ms(2000);
    net_cmd("ATE0\r\n", "OK", 20);          /* 关回显 */
    net_cmd("AT+CIPMUX=0\r\n", "OK", 20);   /* 单连接 */
    net_cmd("AT+CIPMODE=0\r\n", "OK", 20);  /* 普通传输模式(非透传) */

    /* 3. WiFi (连接耗时5s+, 超时10s) */
    while (net_cmd("AT+CWMODE_CUR=1\r\n", "OK", 30))
        delay_ms(500);
    snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, pass);
    retry = 0;
    while (net_cmd(cmd, "GOT IP", 1000))
    {
        net_log("[net] join ap retry %u\r\n", ++retry);
        delay_ms(1000);
    }
    net_log("[net] wifi OK\r\n");

    /* 4. TCP */
    net_tcp_connect();

    /* 5. MQTT 登录: 3s 轮询等 CONNACK; 失败必重连TCP再重登(防重复CONNECT违规) */
    {
        uint8_t rty = 0;
        for (;;)
        {
            uint8_t r = net_mqtt_login();
            if (r == 0)
            {
                net_log("[net] mqtt login OK\r\n");
                break;
            }
            net_log("[net] mqtt login retry %u (r=%u)\r\n", ++rty, r);
            net_cmd("AT+CIPCLOSE\r\n", "", 50);
            net_tcp_connect();
            delay_ms(500);
        }
    }

    /* 6. 订阅命令主题, 等 SUBACK (90 03); 失败自愈时必须重新登录 */
    {
        uint8_t pkt[192];
        uint8_t rty = 0;
        for (;;)
        {
            uint16_t len = MQTT_BuildSubscribe(pkt, 1, MQTT_TOPIC_SUB);
            uint16_t t;
            uint8_t got = 0;

            USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
            ipd_clear();
            USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

            if (net_mqtt_send(pkt, len) == 0)
            {
                for (t = 0; t < 300; t++)       /* 3s 等 SUBACK */
                {
                    delay_ms(10);
                    if (ipd_contains(0x90, 0x03))
                    {
                        got = 1;
                        break;
                    }
                }
                if (got)
                {
                    net_log("[net] subscribe OK (%s)\r\n", MQTT_TOPIC_SUB);
                    break;
                }
            }
            net_log("[net] subscribe retry %u, ipd=%u resp:%.40s\r\n",
                    ++rty, ipd_len, recv_buf);
            /* 无会话/断链: 重连TCP + 重新登录, 再继续订阅 */
            net_log("[net] link recovery...\r\n");
            net_cmd("AT+CIPCLOSE\r\n", "", 50);
            net_tcp_connect();
            if (net_mqtt_login() != 0)
                net_log("[net] re-login fail, will retry\r\n");
            delay_ms(500);
        }
    }
}

/* 把下行报文以十六进制打出来(前 64 字节) */
static void dump_ipd(uint16_t n)
{
    uint16_t i, m = n < 64 ? n : 64;
    net_log("[net] IPD(len=%u): ", n);
    for (i = 0; i < m; i++)
        net_log("%02X ", ipd_buf[i]);
    net_log("\r\n");
}

/* 主循环轮询: 下行报文完整且空闲后, 复制载荷交付上层
 * 返回 1 = *payload 指向 NUL 结尾的文本载荷(下一次调用前有效) */
uint8_t Net_GetDownlink(const char **payload, uint16_t *plen, const char **request_id)
{
    uint16_t pend, pstart = 0;
    uint8_t  parsed = 0;
    uint16_t n = 0;     /* 必须与 DOWN_BUF_SIZE 同级:uint8 会在 255 回绕,越界判据恒真 */
    uint16_t i;

    *payload = NULL;
    *plen = 0;
    *request_id = NULL;
    down_request_id[0] = '\0';

    if (ipd_len == 0)
        return 0;

    /* ★ 空口判据: 距最后一个字节空闲 >120ms 才算收完(主循环是微秒级, 不能用"两圈不变") */
    if (ipd_st != 0 || (uint32_t)(g_sys_ms - ipd_last_ms) < 120)
        return 0;

    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);

    pend = ipd_len;
    if (pend > IPD_BUF_SIZE - 1) pend = IPD_BUF_SIZE - 1;

    /* --- 按 MQTT PUBLISH 结构定位载荷起点 --- */
    if (pend > 4 && (ipd_buf[0] >> 4) == 0x03)
    {
        uint16_t q = 1, tl = 0;
        while (q < pend && (ipd_buf[q] & 0x80)) q++;    /* 剩余长度变长编码 */
        if (q < pend) q++;
        if (q + 2 <= pend)
        {
            uint16_t topic_start, topic_end, k;
            static const char rid_key[] = "request_id=";
            const uint16_t rid_key_len = (uint16_t)(sizeof(rid_key) - 1);

            tl = (uint16_t)(((uint16_t)ipd_buf[q] << 8) | ipd_buf[q + 1]);
            q += 2;
            topic_start = q;
            topic_end = (uint16_t)(q + tl);
            if ((uint32_t)q + tl <= pend)
            {
                /* IoTDA 命令 request_id 位于 MQTT topic,不在 JSON 载荷里。 */
                for (k = topic_start; k + rid_key_len <= topic_end; k++)
                {
                    if (memcmp(&ipd_buf[k], rid_key, rid_key_len) == 0)
                    {
                        uint16_t src = (uint16_t)(k + rid_key_len);
                        uint16_t dst = 0;
                        while (src < topic_end && dst < sizeof(down_request_id) - 1)
                            down_request_id[dst++] = (char)ipd_buf[src++];
                        down_request_id[dst] = '\0';
                        break;
                    }
                }

                pstart = topic_end;
                if ((ipd_buf[0] & 0x06) != 0)            /* QoS>0 还有 2 字节报文 ID */
                    pstart += 2;
                parsed = 1;
            }
        }
    }
    if (!parsed || pstart >= pend)
    {
        dump_ipd(pend);                     /* 非 PUBLISH/异常载荷: 打出原文便于排查 */
        USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
        ipd_clear();
        return 0;
    }

    /* --- 关中断复制载荷到交付缓冲(0x00→'.' 文本化) --- */
    for (i = pstart; i < pend && n < DOWN_BUF_SIZE - 1; i++)
    {
        down_buf[n++] = (ipd_buf[i] == 0x00) ? (uint8_t)'.' : ipd_buf[i];
    }
    down_buf[n] = '\0';

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    ipd_clear();

    *payload = down_buf;
    *plen = n;
    if (down_request_id[0] != '\0')
        *request_id = down_request_id;
    return 1;
}

uint8_t Net_CommandReply(const char *request_id, uint8_t result_code)
{
    char topic[160];
    char json[96];
    uint8_t pkt[320];
    int topic_len, json_len;
    uint16_t len;

    if (request_id == NULL || request_id[0] == '\0')
        return 0;       /* 旧版自定义主题没有 request_id,无需 IoTDA 回执 */

    topic_len = snprintf(topic, sizeof(topic),
                         "$oc/devices/%s/sys/commands/response/request_id=%s",
                         MQTT_USERNAME, request_id);
    json_len = snprintf(json, sizeof(json),
                        "{\"result_code\":%u,\"response_name\":\"COMMAND_RESPONSE\","
                        "\"paras\":{}}", result_code);
    if (topic_len < 0 || topic_len >= (int)sizeof(topic)
        || json_len < 0 || json_len >= (int)sizeof(json))
    {
        net_log("[net] command reply overflow\r\n");
        return 1;
    }

    len = MQTT_BuildPublish(pkt, topic, json);
    if (net_mqtt_send(pkt, len) != 0)
    {
        net_log("[net] command reply fail\r\n");
        return 1;
    }
    return 0;
}

uint8_t Net_Publish(const char *json)
{
    uint8_t pkt[512];   /* IoTDA services/properties 外层会增加约 55 字节 */
    uint16_t len = MQTT_BuildPublish(pkt, MQTT_TOPIC_PUB, json);
    if (net_mqtt_send(pkt, len) != 0)
    {
        net_log("[net] publish fail\r\n");
        return 1;
    }
    return 0;
}

uint8_t Net_Heartbeat(void)
{
    uint8_t pkt[4];
    uint16_t len = MQTT_BuildPing(pkt);
    return net_mqtt_send(pkt, len);
}

/* 诊断: 打印收字节/溢出/下行包统计 */
void Net_PrintStats(void)
{
    net_log("[net] stats rx=%lu ore=%lu ipd=%lu\r\n",
           (unsigned long)rx_total, (unsigned long)ore_total, (unsigned long)ipd_total);
}

#endif /* NET_ENABLE */
