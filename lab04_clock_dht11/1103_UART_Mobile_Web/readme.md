# STM32 UART → DHT11 → Web Monitor

路线B实现：STM32CubeMX 配置、Keil MDK、ARM Compiler 6。开发板继续完成 LCD、
TIM6 软件时钟、TIM7 数码管、按键和 DHT11 采集；USART1 经板载 USB 串口桥向
Windows 网关发送文本遥测，手机和电脑通过 HTTP 查看。

## 目录

- Keil 工程：`MDK-ARM/Template.uvprojx`
- CubeMX：`Template.ioc`
- 固件应用：`Core/Src`、`Core/Inc`
- Python 网关：`gateway/`
- 网页：`gateway/static/`
- 主机测试：`tests/host`、`tests/gateway`
- 实板证据：`tests/hardware`
- 报告：`实验报告.md`、`测试记录.md`
- 烧录产物：`MDK-ARM/Template/Template.axf`、`Template.hex`

## 安装和启动

```powershell
cd D:\stm32Project\UartDhtWebLab
py -3.12 -m pip install -r requirements.txt
.\start_gateway.ps1 -SerialPort COM6 -BindAddress 0.0.0.0 -HttpPort 8765
```

本机浏览器：

```text
http://127.0.0.1:8765
```

同一 Wi-Fi/热点中的手机：

```text
http://<电脑在该网络的IPv4地址>:8765
```

本次电脑 WLAN 地址为 `10.143.49.213`，因此当前 Wi-Fi 路径是
`http://10.143.49.213:8765`。若 Windows 防火墙阻止，需要允许 Python 的专用
网络监听。

只测试网页时：

```powershell
.\start_simulator.ps1
```

模拟页面固定使用 8766，并显示醒目的 `SIMULATION` 标记。模拟结果不能作为
实板验收。

## 协议

上行 ASCII/CRLF：

```text
ENV,42,630,208,2026-11-28 Saturday 13:02:22
ERR,43,3,2026-11-28 Saturday 13:02:24
ACK,PROBE
ACK,TIME
TIME,OK,2026-11-28 Saturday 13:03:00
TIME,ERR,INVALID
```

下行为 `7×0xFF` 边界探测加原七字节日期时间。`0xFF` 不是合法年份偏移，因此
可以清除此前 1–6 字节错位。

## 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\host\run_tests.ps1
py -3.12 -m unittest discover -s tests/gateway -p "test_*.py" -v
node --check gateway\static\app.js
```

Keil 重建和下载：

```powershell
& 'D:\Keil_v5\UV4\UV4.exe' -r `
  '.\MDK-ARM\Template.uvprojx' -j0 -o '.\MDK-ARM\build_result.txt'
& 'D:\Keil_v5\UV4\UV4.exe' -f `
  '.\MDK-ARM\Template.uvprojx' -o '.\MDK-ARM\flash_result.txt'
```

## 端口与地址

- `8765`：实际电脑网关。
- `8766`：独立模拟服务，只能用于界面测试。
- `9000`：本 USB 方案不监听；保留为 ESP 直连 Wi-Fi 参考端口。
- `127.0.0.1`：电脑回环，手机不能使用。
- `10.143.49.213`：本次电脑 WLAN 地址，不属于 ESP 或 STM32。

## 基础版边界

没有 RTC，复位恢复 `2026-11-28 09:41:33`，日期不自动跨日，断电不保持。
网关最多缓存 180 个有效样本，重启清空。超过 7 秒没有 ENV 即过期。ERR 和
串口断开时保留最后读数，但不会显示为正常新鲜数据。
