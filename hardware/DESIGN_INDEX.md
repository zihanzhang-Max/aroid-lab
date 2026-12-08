# 工程图索引 / Engineering Drawing Index

2026-12-08 · RD-04 / [Issue #13](https://github.com/zihanzhang-Max/aroid-lab/issues/13)

图纸编号与研发任务编号属于不同命名空间。所有SVG为可编辑功能示意，不是施工图、CFD或实测数据。Baseline仅指已确认的功能范围，不等于实物验证。当前没有Verified图纸。

| 编号 | 图名 | 状态 | 关联需求 |
|---|---|---|---|
| HW-01 | [系统总体架构](architecture/HW-01_system_v0.5.svg) | Candidate | SW-01 / SC-01 |
| HW-02 | [正压新风风道](airflow/HW-02_airflow_v0.5.svg) | Candidate | VC-01 / ST-01 |
| HW-03 | [PTC防凝露与排水](airflow/HW-03_condensation_v0.5.svg) | Candidate | ST-01 / TC-02 |
| HW-04 | [MVP-01传感器接线](wiring/HW-04_mvp01_sensors.svg) | Baseline（功能基线） | MVP-01 |
| HW-05 | [电源与驱动功能关系](wiring/HW-05_power_v0.5.svg) | Candidate | SC-01 |
| HW-06 | [GPIO分配与边界](wiring/HW-06_gpio_v0.5.svg) | Candidate | SW-01 / SC-01 |
| HW-07 | [电控盒功能布局](enclosure/HW-07_control_box_v0.5.svg) | Candidate | ST-01 / SC-01 |
| HW-08 | [传感器空间布局](enclosure/HW-08_sensor_layout_v0.5.svg) | Candidate | ST-01 / HC-LC-01 |
| SW-01 | [软件模块与控制仲裁](../algorithms/diagrams/SW-01_control_architecture.svg) | Draft | SW-01 / SC-01 |
| SW-02 | [PI温控反馈](../algorithms/diagrams/SW-02_temperature_PI.svg) | Draft | TC-01 |
| SW-03 | [预通风与动态余热散热](../algorithms/diagrams/SW-03_post_cooling.svg) | Draft | TC-02 |
| SW-04 | [自动整定与回退](../algorithms/diagrams/SW-04_auto_tuning.svg) | Draft | TC-03 |

## 管理规则

- Draft：初步稿；Candidate：待验证候选；Baseline：已确认设计基线；Verified：实际测试通过；Archived：历史归档。
- 标题栏记录图号、版本、状态、关联需求、日期。修改通过分支、提交和PR；验收记录关联实际硬件、固件SHA、参数、测试工况与结果。
- SVG为源文件；后续CAD等保留可编辑原件，PNG用于照片/效果图，PDF用于正式资料归档。图纸与BOM、需求、测试同步维护。
- [历史版本登记](archive/v0.3/README.md)：旧PDF原件待二进制上传，其他历史图片待找回；不得使用旧图装配V0.5。
- 公共仓库不存私人采购链接、网络凭据及站点令牌。
