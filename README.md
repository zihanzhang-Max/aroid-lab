# Aroid Lab

面向绒面花烛等天南星科植物的小型环境监测与闭环控制研发项目。

**当前状态：原型研发，未完成整机验证。** 本仓库公开；不保存个人采购链接、账号数据、网络凭据或私有站点访问令牌。

## 2026-12-17 源码冻结基线

- [版本状态与验收边界](docs/releases/2026-12-17-cloudbase-baseline.md)
- [V0.5.3 ESP32-C3 历史固件（公开脱敏归档）](firmware/archive/v0.5.3/README.md)
- [V0.7 微信小程序与腾讯云联调工程（公开脱敏）](cloud/wechat/v0.7/README.md)
- V0.6.0 腾讯云固件尚未合并或烧录；历史数据导入、聚合、真机、远程控制仍待验证。

## 研发阶段

- MVP-01：USB供电的 ESP32-C3、PCA9548A、两颗 SHT30、BH1750；环境采集及本地 Web 监测。固定范围不包括 DS18B20 或执行器。
- MVP-02：DS18B20、执行器、正压新风、温控及多变量协调。PTC 在独立安全保护验证前保持禁用。

## 仓库索引

- [研发基线与任务](docs/requirements.md)
- [硬件与风道](hardware/README.md)
- [软件架构](firmware/README.md)
- [控制算法设计](algorithms/README.md)
- [植物参数管理](profiles/README.md)
- [测试与验收](tests/README.md)
- [Lab 与 GitHub 关联规则](docs/traceability.md)
- [变更记录](CHANGELOG.md)

Aroid Lab 管理实时 BOM、研发任务和实物测试；本仓库管理版本化技术资产。任务编号用于双向追溯。目前尚未部署自动同步，也未发布已验证固件。

本项目的文档参数是研发候选值，不是已认证的安全设计或植物养殖标准。
