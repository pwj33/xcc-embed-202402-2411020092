# 最终构建产物

| 文件 | 大小 | 生成时间 | SHA-256 |
| --- | ---: | --- | --- |
| `MDK-ARM/Template/Template.axf` | 261,544 bytes | 2026-12-01 16:53:57 | `B71264E107213A7C6AEBF9037E06A875EC03C61058B6611E1D8DF16B39400E8F` |
| `MDK-ARM/Template/Template.hex` | 112,085 bytes | 2026-12-01 16:53:57 | `35858C2013950396D34FE743F82F9F78F1F535CA8A1A0939BF9992990193EE08` |

最终 Keil 构建：

```text
Program Size: Code=25680 RO-data=14136 RW-data=16 ZI-data=1848
"Template\Template.axf" - 0 Error(s), 15 Warning(s).
```

最终下载日志：

```text
Erase Done.Programming Done.Verify OK.Application running ...
```

警告来自课程要求保留的 GBK 中文字模索引，不涉及应用逻辑。
