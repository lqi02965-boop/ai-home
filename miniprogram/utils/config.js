// 全局配置:连接模式与云端参数
module.exports = {
  // 'mock'  = 本地模拟设备(当前默认,UI 全功能可操作)
  // 'cloud' = 云端 MQTT over WebSocket(M3 接,平台定后填写 cloud 字段并把 linkMode 改为 'cloud')
  linkMode: 'mock',

  cloud: {
    // TODO(M3): 云平台三选一后填写
    //   巴法云:  wss://bemfa.com:9443/...   (MQTT over WSS)
    //   OneNET:  平台提供的 WSS 接入点
    //   自建:    EMQX/Mosquitto 的 WSS 端口
    wssUrl: '',
    cmdTopic: 'aihome/cmd',     // 小程序 → 设备(下行指令)
    stateTopic: 'aihome/state', // 设备 → 小程序(上行状态,周期 5s + 指令回执)
    username: '',
    password: '',
    clientId: 'aihome-mp'
  }
};
