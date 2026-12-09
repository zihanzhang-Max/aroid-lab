# 硬件与风道设计（V0.5候选）

- 箱体暂定40×40×60 cm（96 L）。主动低位正压进气，对侧高位被动排气；风扇定速启停，不使用未获支持的供电PWM。
- 外置50 W PTC与风扇独立控制；PTC铭牌电压、启动电流、表面温度、耐湿条件和最小安全风量待核。
- 四路YYNMOS-4候选：CH1补光、CH2风扇、CH3雾化、CH4 PTC。单路10 A为商家标称，持续电流、整板总电流、3.3 V触发、启动默认关断及端子温升待核。12 V/10 A电源暂定；雾化器现有BOM为5 V，具体型号/供电方案待确认。
- DS18B20三线3.3 V、4.7 kΩ上拉，GPIO3候选；测送风温度，不能替代独立硬件保护。
- 16AWG红黑动力线候选；主路载流和端子能力另核。信号用合适的低电流线束，禁止杜邦线承担动力电流。
- 电控盒干区；SHT30防滴、透气保护，不封感湿孔；BH1750透明罩后校准。穿线密封按外径匹配。
- PTC耐热隔离风道、防触碰、防滴；向湿区排水的坡度及止回/导流件需验证。正压运行能降低回流，但停风后仍可能扩散凝露。
- 独立过热切断、风流联锁及支路/主路保护完成前，禁止加热。软件、保险丝和PTC自限温均不能替代独立过热保护。

本文件不是施工图。最终接线、额定参数、气流和温升均须核验。

## MVP-01 传感器基线

USB供电，GPIO4 SDA、GPIO5 SCL；PCA9548A 3.3V，CH0箱内SHT30、CH1箱外SHT30、CH2 BH1750；独立四芯线束，统一电源及GND分配。MVP-01不包括DS18B20、MOSFET、PTC或其他执行器。

## 工程图预览

[完整索引与版本规则](DESIGN_INDEX.md) · [历史版本登记](archive/v0.3/README.md)

### HW-01 · 系统总体架构

状态：Candidate；关联：SW-01 / SC-01。

![系统总体架构](architecture/HW-01_system_v0.5.svg)

### HW-02 · 正压新风风道

状态：Candidate；关联：VC-01 / ST-01。

![正压新风风道](airflow/HW-02_airflow_v0.5.svg)

### HW-03 · PTC防凝露与排水

状态：Candidate；关联：ST-01 / TC-02。

![PTC防凝露与排水](airflow/HW-03_condensation_v0.5.svg)

### HW-04 · MVP-01传感器接线

状态：Baseline（功能基线）；关联：MVP-01。

![MVP-01传感器接线](wiring/HW-04_mvp01_sensors.svg)

### HW-05 · 电源与驱动功能关系

状态：Candidate；关联：SC-01。

![电源与驱动功能关系](wiring/HW-05_power_v0.5.svg)

### HW-06 · GPIO分配与边界

状态：Candidate；关联：SW-01 / SC-01。

![GPIO分配与边界](wiring/HW-06_gpio_v0.5.svg)

### HW-07 · 电控盒功能布局

状态：Candidate；关联：ST-01 / SC-01。

![电控盒功能布局](enclosure/HW-07_control_box_v0.5.svg)

### HW-08 · 传感器空间布局

状态：Candidate；关联：ST-01 / HC-LC-01。

![传感器空间布局](enclosure/HW-08_sensor_layout_v0.5.svg)

独立安全保护未验证前禁止启用PTC；所有候选额定值、端子、GPIO和安装尺寸须复核。图纸均非施工图。
