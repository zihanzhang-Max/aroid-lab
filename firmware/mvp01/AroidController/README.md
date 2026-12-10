# AroidController V0.3.1 — MVP-01 监测候选版

状态：Candidate。ESP32-C3 监测固件。保留 V0.2.0 的本地 AP、Web、传感器、配方设置、2 秒采样、5 分钟 RAM 历史、CSV 导出和 DLI 逻辑；增加可选 MQTT/TLS 遥测。没有启用任何执行器输出，不控制灯、雾化器、风扇或加热器。

## 本地热点

- SSID：Aroid-Monitor
- 密码：aroid2026（固定研发原型密码，不提供网页修改功能）
- 管理地址：http://192.168.4.1
- 热点仅用于本地管理；不要做公网端口转发。当前 Web 页面没有应用层账户认证。

## 传感器与接线

| ESP32-C3 | PCA9548A 上游 |
|---|---|
| 3V3 | VCC |
| GND | GND |
| GPIO4 | SDA |
| GPIO5 | SCL |

PCA9548A 地址预设 0x70，按模块实物核对。下游传感器供电与 I²C 上拉均为 3.3 V；各传感器分别接独立通道。

| 通道 | 器件 | I²C 地址 |
|---|---|---|
| CH0 | 箱内 SHT30 | 0x44 |
| CH1 | 箱外 SHT30 | 0x44 |
| CH2 | BH1750 | 0x23 |

## 工程文件

- AroidController.ino：主程序、采样、Web API、STA/AP 管理及任务调度
- CloudMqtt.h：可选 MQTT/TLS 遥测适配器
- MuxBus.h：PCA9548A 通道选择与读回校验（沿用 V0.2.0）
- webpage.h：本地监测网页（沿用 V0.2.0）
- secrets.example.h：配置示例，不含真实凭据
- BUILD_STATUS.txt：当前验证范围与限制

以上文件放在同一 Arduino sketch 文件夹中。

## Arduino IDE

- Arduino IDE 2.x；ESP32 Arduino Core 3.x
- Board：ESP32C3 Dev Module
- USB CDC On Boot：Enabled
- Flash Size：按实际板卡设置（此前使用 4MB）
- Serial Monitor：115200 baud
- Erase All Flash Before Sketch Upload：Disabled

使用 PubSubClient 2.8.0 时，需在 Arduino Library Manager 安装该库。云端遥测为可选功能；本地 secrets.h 未配置或未启用云端开关时，固件保持本地监测模式。

## 私有配置与安全边界

将 secrets.example.h 复制为本地 secrets.h，再按自己的环境填写 Wi-Fi、MQTT 用户凭据及 Root CA。真实 secrets.h、Wi-Fi 密码、MQTT 密码、CA 证书及私钥不得提交 Git。仓库已排除 secrets.h、certs/ 和常见证书文件。

## 当前实测与待验证

用户提供的 ESP32-C3 运行日志显示：CH0 SHT30 0x44 ACK、CH1 SHT30 0x44 ACK、CH2 BH1750 0x23 ACK，并有连续传感器读数；用户确认本地 AP 密码问题已解决。设备端完整 MQTT/TLS 连接及持续云端遥测仍需以设备日志确认。长时间稳定性、传感器校准、整机环境表现及生产安全尚未验收。
