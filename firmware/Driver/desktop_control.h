#ifndef DESKTOP_CONTROL_H
#define DESKTOP_CONTROL_H

#include "dht11.h"

/* ABI v4: 32 little-endian 32-bit words; PC writes only words 7..10,23.
 * Commit args first, cmd_seq last. Firmware owns all other words.
 * Never pin an SRAM address: desktop reads symbol from this build's map.
 */
typedef struct {
    uint32_t magic, version, size, state_seq;
    uint32_t uptime_ms, ack_seq, result, cmd_seq;
    uint32_t opcode, arg0, arg1, leds;
    uint32_t fan_on, fan_dir, fan_speed, servo_angle;
    uint32_t curtain_pos, curtain_busy, dht_valid, temp_x10;
    uint32_t humi_x10, dht_error, dht_last_ok_ms, host_heartbeat;
    uint32_t failsafe, servo_pwm, window_motion, window_remaining_ms;
    uint32_t window_position, window_open_ms, window_close_ms, curtain_speed;
} desktop_mailbox_t;

extern volatile desktop_mailbox_t g_desktop_mailbox;
void desktop_init(void);
void desktop_tick(uint32_t now);
void desktop_sensor(const dht11_data_t *data, uint8_t error, uint32_t now);

#endif
