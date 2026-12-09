# AroidController V0.2.0 — MVP-01 联调候选版

状态：Draft；基于历史 V0.1.0，保留监测功能，适配 PCA9548A。不控制任何执行器；不接DS18B20、MOSFET、PTC、12V电源。关联 [Issue #17](https://github.com/zihanzhang-Max/aroid-lab/issues/17)。

## 接线（先断电）

| ESP32-C3 | PCA9548A 上游 |
|---|---|
| 3V3 | VCC |
| GND | GND |
| GPIO4 | SDA |
| GPIO5 | SCL |

PCA9548A 地址预设 0x70（A0/A1/A2低，RESET保持高，按模块实际设计核对）。下游各传感器的 VCC/GND 从3.3V/GND统一分配，SDA/SCL各自接对应通道，不把通道信号并联。

| 通道 | 器件 | I²C地址 | 信号 |
|---|---|---|---|
| CH0 | 箱内SHT30 | 0x44 | SD0/SC0 |
| CH1 | 箱外SHT30 | 0x44 | SD1/SC1 |
| CH2 | BH1750 | 0x23 | SD2/SC2 |

BH1750 ADDR低电平（按模块实物）；I²C所有上拉至3.3V。接头顺序以丝印为准，不以线色猜测。先只接复用器，再逐路断电接入传感器。

## Arduino IDE

1. 下载分支或仓库ZIP并解压。打开本目录的 AroidController.ino；MuxBus.h、webpage.h 必须保持同一目录。
2. 使用现有 ESP32 Arduino Core 3.x，板型 ESP32C3 Dev Module；USB CDC On Boot = Enabled；Flash Size = 4MB（核对实际板型）。不安装第三方传感器库。
3. 点击验证，再上传。串口115200；打开串口后按一次RESET（不短接引脚）。
4. 串口显示复用器0x70及CH0/1/2预期地址ACK/MISSING，并显示 Aroid-Monitor 热点的设备生成密码。密码仅本地保存；不要上传含密码的截图或日志。首次生成16字符随机密码，保存到NVS；如存储失败则重启后可能变化。
5. 手机或电脑连接 Aroid-Monitor，访问 http://192.168.4.1 。如系统提示无互联网，保持连接。可选复制 secrets.example.h 为 secrets.h，填本地Wi-Fi凭据后重新编译；该文件由.gitignore排除。仅可信局域网使用，禁止公网端口转发；Web没有应用层账户认证。

## 变更与数据规则

- GPIO4/5，100kHz，50ms总线超时；每次只选通一个通道，验证复用器控制寄存器，读取后关闭通道。SHT30 CRC校验，BH1750无效值不当作零。
- 约2秒采样，网页约2秒刷新。每次采样包含短暂阻塞式传感器转换等待（约230ms，故障时可能更长）；暂非实时执行器固件。
- Web显示复用器状态及通道故障；断线后下个采样周期重试。若下游物理故障把总线拉低，软件可能无法切换，须断电排查或按模块说明复位PCA。
- 历史保持每5分钟一条、最多288点RAM，重启清空；CSV导出。时钟同步、空气VPD、露点、PPFD/DLI估算沿用V0.1.0。DLI不是PAR实测，需按光源校准；默认UTC+8。
- 独立NVS命名空间 aroid02，避免旧地址版本的数据混入；原V0.1.0设置不自动迁移。目标配方仅显示，不控制植物环境。
- 参考：TI PCA9548A产品资料 https://www.ti.com/product/PCA9548A ；Arduino ESP32 I²C API https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2c.html 。

## 今天的验收
| Lab编号 | 方法 | 通过条件 |
|---|---|---|
| AC-01 | 仅接PCA，再逐路接入 | 0x70、CH0 0x44、CH1 0x44、CH2 0x23，预期ACK |
| AC-02 | 两颗SHT30并排比较，然后仅改变一颗周围环境；遮挡光照探头 | 对应通道独立变化，数值合理，Web/串口一致；不要直接喷湿传感器 |
| AC-03 | 断电后拔掉一条传感器线，再上电；断电恢复连接后复测 | 缺失通道显示无效，其他通道在总线未被拉低时正常；重启恢复；热点密码保持（NVS正常） |

编译输出、Flash/RAM、串口记录、网页截图、各通道读数、断电重启结果写入Lab。不要把含Wi-Fi凭据的内容提交公开仓库。未实测前不标记Verified。
