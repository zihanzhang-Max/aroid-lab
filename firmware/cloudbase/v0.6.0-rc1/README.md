# Aroid Lab AL-001 — ESP32 V0.6.0-rc1

**监测链路候选版，非生产发布；未完成 ESP32 目标编译、烧录和真机验证。** 基于已冻结的 V0.5.3（Git a51fd3521f408c6711e314eb577a723da61b93c5）。旧版工程不变。

## 本次改动及边界
- 移除 CloudMqtt.h 和 PubSubClient；使用 ESP32 Arduino Core 自带 WiFiClientSecure + HTTPClient，HTTPS POST /api/v1/device，校验可信根 CA，不关闭证书校验。每批 X-Device-Key，禁止重定向。
- 每 2 秒采样，网络任务正常每 10 秒上传（启动首批可能更早），一个批次 1–20 条，同一 UTC 五分钟桶。HTTP 200/201 才释放待发批次；重试沿用相同批次编号和内容，退避 10–60 秒。队列 300 条（约 10 分钟），另有最多 20 条待确认。RAM 缓存，断电丢失；满队列丢弃新样本并计数；400/409/413 批次拒绝计数后丢弃，不会无限堵塞。未同步时间不伪造采样时间，倒退/重复时间戳跳过并计数。不能替代持久化断网缓存；当前云 rollup 仅重算最近 15 分钟，超窗补传需要后台重算。
- 原 Calibration.h、MuxBus.h、ManualLogic.h 文件逐字节保留。CH0 为基准，CH1 校正仍用 V2.1 M02（未重新拟合）；新云主字段 to/ho 使用旧模型的校正值，raw.to/ho 保存实测值，raw.to_cal/ho_cal 保存计算值，raw.vpd_out/vpd_out_cal/cal_range 保存辅助信息。旧数据库缺乏校正溯源，历史序列跨版本可能存在口径变化；请保留实验时间标注。CH0 VPD、DLI 原公式保留；PPFD 仍为 Lux/factor 估算。
- 本地 AP、192.168.4.1、NVS 配方、历史 CSV、本地手动控制保留；云端状态改为最近 60 秒有成功上报。`outputs` 是 MCU 指令状态，不是物理执行反馈。
- **本版不处理云端控制指令，也不发执行回执**。保持 appApi/deviceApi 的 CONTROL_ENABLED=false。PTC 本地加热编译期默认关闭；其他本地负载原逻辑不变，仅在有人监督及独立硬件保护合格后接入。排风扇仅开关（0/100），不可承诺 PWM。未验证水位/风流/独立超温保护前，不接加热和加湿负载。独立硬件下拉、过流保护和断电开关必须核对。OTA 尚未实现。

## 本机准备（不需要设备即可验证编译）
1. 解压至独立目录。不要覆盖 V0.5.3 或原 secrets.h。把 secrets.example.h 复制为 secrets.h；设置 AROID_AP_PASSWORD（独立 8–63 位）、AROID_WIFI_SSID、AROID_WIFI_PASS、AROID_CLOUD_URL、AROID_DEVICE_KEY（此前生成的 64 位 hex）；填入经可信系统证书库验证的网关根 CA PEM，最后 AROID_CLOUD_CONFIGURED=1。旧 MQTT 密钥/CA 不可复用。不把 secrets.h 发给任何人或 Git。
2. 本地无网关凭据的编译检查，可把 Options040.h AROID_LOCAL_ONLY=1，仍需 AP 密码；这个编译不覆盖 HTTPS 网络分支。完整云分支编译需设置上述宏，可用测试占位值做仅编译检查，不允许烧录占位配置。根 CA 必须实际核对；严禁 setInsecure()。默认网关域名正式使用限制另行核对。
3. Arduino IDE 选 ESP32C3 Dev Module，Arduino-ESP32 3.3.10，Flash 4MB、PartitionScheme=default、USB CDC On Boot Enabled、Erase All Flash Before Sketch Upload Disabled。点验证，不必插设备。记录程序分区与全局变量占用；超过分区或 RAM/堆余量不足不得烧录。旧版历史编译 1,193,959 / 1,310,720 B，不代表新版本。
4. 回家先断开负载、备份旧工程及设备 RAM CSV，再烧录。串口 115200。确认启动、AP、CH0/CH1/CH2、NTP、HTTP 201/200，微信监测显示 V0.6.0-rc1。核对数据库 raw 字段与原始/校正关系；确认真实值不是测试值。
5. 断网 30–60 秒后恢复，检查队列清空、同批次重试无重复、采样时间不跳；检查 /api/diagnostics 的 cloudQueue/cloudPending/cloudDropped/cloudUntimed/cloudRejected/cloudLastHTTP、freeHeap/minFreeHeap。连续运行、时间同步、内存、故障恢复通过后再进入远程控制。旧固件可用原工程及原 secrets.h 回退；不清除 NVS。

## 现有验证
- 本地 g++ 编译并运行 tests/cloud_batch_test.cpp，通过边界、重复时间、JSON null、缓冲区限制检查。
- Node.js 使用当前 deviceApi 原源码 + 模拟数据库验证正常写入、重复 200、冲突 409、跨桶 400、raw 与校正、未知输出、关闭控制；未调用生产腾讯云。
- ESP32 编译、真实 CA/TLS、RAM/Flash、真机均待验证。禁止将这次宿主机测试等同于实际目标编译。

## 复现宿主机测试
```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/cloud_batch_test.cpp -o /tmp/aroid-batch-test
/tmp/aroid-batch-test >/tmp/aroid-samples.jsonl
node tests/device_contract_test.js /path/to/cloud/wechat/v0.7/cloudfunctions/deviceApi/index.js /tmp/aroid-samples.jsonl
```
