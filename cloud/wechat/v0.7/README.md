> 2026-12-17 公开冻结说明：用户已完成云函数、数据库索引、网关及定时触发器配置，并验证模拟设备 401/400/201 和小程序实时显示。实际历史导入、聚合执行、真机和远程控制尚未验证。此归档从已交付的配置版脱敏；使用前在开发者工具填写真实 AppID，在 miniprogram/config.js 填写真实 EnvID。原 README 以下为交付时说明。V0.5.3 已恢复并另行归档；CloudTransport.h 仍仅为适配模块。

# Aroid Lab V0.7 · 微信云开发迁移联调包

**状态：本地生成、静态语法检查；未登录或部署到用户腾讯云，未连接实物。** 适用于已绑定小程序的传统文档型 CloudBase 环境。PG 环境须先验证 PG Document、SDK 版本及 OPA 权限，不可直接照搬。该包不是完整可烧录固件；未取得 V0.5.3/后续最新源码。默认不允许控制输出。设备及业务接口均为新协议，不与旧 MQTT 直接兼容。

## 1. 创建与配置

1. 微信开发者工具导入本目录（不要覆盖旧项目目录）。公开版需自行配置 AppID `YOUR_APP_ID` 与 EnvID `YOUR_CLOUDBASE_ENV_ID`。导入时核对复制所得 ID；确认环境绑定目标小程序。使用前确认原环境未承载其他需保留的业务，勿覆盖同名云函数或集合。
2. 在云开发控制台创建 `telemetry_raw`, `telemetry_5m`, `telemetry_day`, `desired`, `commands`, `command_acks` 六个集合。客户端权限均设为仅管理端可读写（或等效策略），不要开放匿名数据库读写；验证云函数服务身份可操作。创建索引：telemetry_raw (device_id,source,latest_ms 降序) 及 (device_id,bucket_ms,_id 升序)；telemetry_5m、telemetry_day (device_id,bucket_ms 升序)，另 telemetry_5m (device_id,bucket_ms,_id)；desired (device_id,expires_at)。commands/command_acks 默认 _id 索引。按控制台报错补充所需索引。
3. 上传部署三个云函数（Node.js，云端安装依赖，传统环境 wx-server-sdk 3.0.1；确认实际可选运行时）。配置 appApi 环境变量 `APP_ID` 为小程序 AppID、`OWNER_OPENID` 为自己的 OPENID（初次在小程序点击“查看我的 OPENID”后填写），`CONTROL_ENABLED=false`。deviceApi 配 `AL001_DEVICE_KEY`（用 `openssl rand -hex 32` 本地生成；不贴聊天、不放前端）、`CONTROL_ENABLED=false`。两个 CONTROL_ENABLED 必须保持一致，初次都为 false。
4. 在 CloudBase HTTP 网关新建 `/api/v1/device` -> deviceApi 事件函数的 HTTP 路由，使用实际 HTTPS 网关域名。该路由不走微信用户登录，由 X-Device-Key 鉴权；配置限流、防护，禁用响应缓存，不记录请求认证头。appApi、rollup 不开放 HTTP 路由。rollup 只允许服务端/定时触发，按控制台实际规则配置 5 分钟定时器（config.json 是模板）。默认域名用于测试，生产域名需按腾讯云要求确认备案及外部访问限制。
5. 编译小程序，确认未授权账号无法读取数据；在 appApi 设置 OWNER_OPENID 后重新部署并刷新。初始没有数据属于正常。所有配置值应保存在本地/云端环境变量中。

## 2. 设备协议 / 联调

`POST https://<实际网关>/api/v1/device`，Content-Type: application/json，X-Device-Key: <设备密钥>。请求结构参考 firmware/payload-example.json（示例时间须替换成实际 UTC 毫秒，示例值只可在测试环境上报）。每批 1–30 个样本，必须在同一 UTC 五分钟桶内，样本时间唯一；固件保留实际采样间隔，约每 10 秒上传一批，跨桶拆批。batch_id 使用随机 boot ID + 单调序号，重试不变；只有 200/201 且 JSON ok=true 才删除本地队列。401/409 不盲目重试。实际字段 ti/hi/to/ho 是原算法工作值，raw 对象须保留传感器原值及含义，不能用修正值替代。coverage 为有效光积分秒数，非百分比。保留原始 DLI、PPFD、校正算法。outputs 是设备报告的实际输出设置百分比，不是负载电流/风速/温度实测。

CloudTransport.h 是 HTTPS 传输适配器，不含采集、解析、控制及缓冲实现；需要把最新 .ino 中 WiFi、校正和 PWM 保留并接入。实际网关 CA 根证书须验证，不用 setInsecure；先完成 NTP。建议独立网络工作任务、非阻塞队列、限内存及带退避的重试；长时间离线完整缓存需实测 Flash 耐久性/容量，不能宣称无丢失。旧 MQTT 切换前须保留源码及原固件二进制、分区和配置备份。OTA 不在本版，需单独核验分区。

命令响应 `commands:[{command_id,actuator,value,expires_at}]`；30 秒有效、绝对输出值、非 toggle。设备应校验命令 ID、过期时间、最新序列/防旧指令覆盖，执行本地安全条件后回传 `acks:[{command_id,actuator,result:'applied'|'rejected',reason:'...'}]`；同一 ID 回执内容不变。必须实现本地超温、缺水、风流、传感器失效、断网、重启安全态、手动优先等后才可联调。PTC、加湿器的启动在本版云函数中硬锁，即使打开 CONTROL_ENABLED 也拒绝；其余输出需先验固件安全处理、命令竞态和重启恢复，禁止直接启用。未验证 PWM 风扇兼容性，不能把百分比认作实际转速。命令与 desired 写入目前不是事务，正式启用需解决并发覆盖/旧指令竞争、完善操作日志及超时策略。

## 3. 历史数据迁移

阿里云现有 SQLite 路径 `/var/lib/aroid-lab/aroid.db`（现场确认）。先在旧服务器保存当前固件、采集器与配置（密钥单独加密，不导入小程序）。将 migration/export_sqlite.py 放到旧服务器，执行 `python3 export_sqlite.py --out /root/aroid_export_YYYYMMDD`。脚本只读源库并做 SQLite online backup，输出完整 original.sqlite、三个集合 JSON Lines、未映射记录、manifest（行数/哈希/表结构）。检查 manifest 和 unmapped；不覆盖生产数据，先导入空测试集合。若云控制台限制单文件大小，按完整行拆分；不要逐行复制到聊天。将 original.sqlite、manifest、未映射及其他实验数据文件放入腾讯云私有存储（不要设置公开读），再将 JSONL 按同名集合导入（导入界面所要求扩展名如为 .json，可复制改名，内容为 JSON Lines）。验证旧行数=映射+未映射、原始批次 samples 总数=映射、校验哈希及关键日期；同一采集时间多行保留在原始记录，统计按采集时刻去重（需核对是否存在真实同秒采样）。源表的 ti/hi/to_c/ho 不假定一定是 raw 或修正值，完整旧行在 legacy_row 内保存。其它旧表完整留在 SQLite 备份中，业务字段尚未逐表迁移。

历史查询 24h/7d 为 5 分钟桶，30d 为北京时间自然日。温湿度等使用有效值均值，每日按有效样本数加权；DLI 和 coverage 本版历史显示区间末的当天累计快照，不是旧 Sites 的区间贡献量，后续应按实际固件累计字段验证再恢复贡献量口径。缺失指标不补零。定时 rollup 每次补算近 15 分钟，日统计在北京时间零点后 15 分钟内重算昨日；超过 15 分钟的迟到记录仍保存在原始集合但需要人工回填聚合（后续添加完整重算与补偿）。旧库最后一个尚未完成桶保留原始记录，不出具统计。历史 CSV 当前导出统计数据；完整 Raw 数据可从云数据库管理端导出，后续添加授权小程序原始数据导出。切换时最终增量备份、去重并核验，不直接删除阿里云。

## 4. 验收与未完成

- 先在测试环境验证认证、重复上报、乱序、断网、数据库和索引、五分钟/日聚合、CSV、真机页面显示。
- 先采集和历史迁移，后联调灯及排风，再验证加湿、PTC 保护。未实测，禁止远程通电测试加热器。
- 业务扩展：自动养殖配方、实验事件、完整原始数据导出、离线缓冲、OTA、历史贡献量一致性、旧 BOM/MVP 研发台账（若需整站迁移）尚未实现。此包用于第一阶段真机联调，不是生产交付。
- 官方文档：https://docs.cloudbase.net/service/access-cloud-function ; https://docs.cloudbase.net/recipes/add-cloud-function-wechat-miniprogram ; https://docs.cloudbase.net/quick-start/pg-in-miniprogram
