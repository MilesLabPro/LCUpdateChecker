## 下一版本 / 未发布

### 用自己的宠物主题

**解压主题文件夹 → 拷进 LiveContainer 的 `Documents/pets` → 打开插件设置，点「宠物形象」选它。**

每个主题占一个子文件夹。例如，`Documents/pets/whale-chan/` 下应直接放着 `theme.json` 和 `assets/`。如果还没有 `pets`，可以自己新建。打开或重新进入「宠物形象」时，插件会自动扫描并列出合规的主题，点一下就能启用。添加新主题无需改代码或重装。

想换位置，可在「宠物形象」→「存储」→「主题目录」中用系统文件夹选择器选中**包含各主题的上级文件夹**。如果列表里找不到主题，先检查解压后是否多套了一层目录，再确认主题支持贴边模式（`miniMode`），且待机素材齐全。

### 从 Clawd on Desk 官方目录下载

打开[官方主题清单](https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/main/catalog-v1.json)，按主题 ID 找到 `archive.url`，下载 ZIP 后按上面的步骤解压、拷贝。`preview.url` 是 WebP 预览图。下表来自清单第 13 版，收录的主题各有使用许可和兼容要求，请先查看对应的 `license`，再选择可用于本插件的主题。

| 主题 ID | 版本 | 官方资源 |
| --- | --- | --- |
| `hash-sage` | 1.0.0 | [下载 ZIP](https://github.com/rullerzhou-afk/clawd-themes/releases/download/hash-sage-v1.0.0/hash-sage-1.0.0.clawd-theme.zip) · [预览](https://github.com/rullerzhou-afk/clawd-themes/releases/download/hash-sage-v1.0.0/hash-sage-1.0.0.preview.webp) |
| `whale-chan` | 1.0.2 | [下载 ZIP](https://github.com/rullerzhou-afk/clawd-themes/releases/download/whale-chan-v1.0.2/whale-chan-1.0.2.clawd-theme.zip) · [预览](https://github.com/rullerzhou-afk/clawd-themes/releases/download/whale-chan-v1.0.2/whale-chan-1.0.2.preview.webp) |
| `doraemon` | 1.0.0 | [下载 ZIP](https://github.com/rullerzhou-afk/clawd-themes/releases/download/doraemon-v1.0.0/doraemon-1.0.0.clawd-theme.zip) · [预览](https://github.com/rullerzhou-afk/clawd-themes/releases/download/doraemon-v1.0.0/doraemon-1.0.0.preview.webp) |
| `clawd-dev-life` | 1.2.0 | [下载 ZIP](https://github.com/rullerzhou-afk/clawd-themes/releases/download/clawd-dev-life-v1.2.0/clawd-dev-life-1.2.0.clawd-theme.zip) · [预览](https://github.com/rullerzhou-afk/clawd-themes/releases/download/clawd-dev-life-v1.2.0/clawd-dev-life-1.2.0.preview.webp) |
| `clawd-alive` | 1.0.0 | [下载 ZIP](https://github.com/rullerzhou-afk/clawd-themes/releases/download/clawd-alive-v1.0.0/clawd-alive-1.0.0.clawd-theme.zip) · [预览](https://github.com/rullerzhou-afk/clawd-themes/releases/download/clawd-alive-v1.0.0/clawd-alive-1.0.0.preview.webp) |

### 插件内的在线下载源

「宠物形象」目前只为鲸鱼娘（`whale-chan` 1.0.2）提供在线下载。直接点选即可，插件按需从 GitHub 的固定提交读取 [theme.json](https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/theme.json)、[LICENSE](https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/d9b6cbb959841dbaedb06d42a96de50a179b1c5d/themes/whale-chan/LICENSE) 和[动画素材](https://github.com/rullerzhou-afk/clawd-on-desk/tree/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/assets)，并校验清单与许可文件的 SHA-256。素材下载地址前缀为 `https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/assets/`。插件不会自动下载上表中的 ZIP。

## LCUpdateChecker 0.6.9

桌面浮窗改为桌面宠物，顾名思义自定义桌宠
