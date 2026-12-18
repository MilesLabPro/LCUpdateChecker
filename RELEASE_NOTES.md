## LCUpdateChecker 0.7.0

### 桌面宠物与贴边主题

- 打开「设置」→「宠物形象」，可以切换内置形象、自定义图片和贴边主题。点当前主题卡片可查看授权与署名。
- 桌宠可自由拖动，松手后能停在屏幕中间。靠近左右边缘时按设定延迟收起，延迟拉到最左即不隐藏。收起后轻点展开，再点打开设置。
- 贴边主题支持按住探头、松开收回，也可在设置中调整自动探头和空闲动作频率。

### 在插件内下载主题

进入「宠物形象」→「下载主题」，查看 Clawd 官方目录中的预览、版本、大小和许可。点选后可查看进度或取消下载。插件校验 ZIP 的大小和 SHA-256，将主题解压到当前主题目录并自动重新扫描。返回「宠物形象」点选即可启用。已有同名文件夹会保留，请先移走旧目录再下载。

本版实测能识别鲸鱼娘（`whale-chan`）和哈希仙人（`hash-sage`）。目录中的 `doraemon`、`clawd-dev-life` 和 `clawd-alive` 当前版本使用 SVG，下载后会显示「暂不可用」。内置哆啦A梦仍可直接使用。各主题的使用范围见官方清单中的许可说明。

### 内置 Codex Pets 下载源（codex-pets.net）

「宠物形象」→「下载主题」里除了 Clawd 官方目录，还内置了 [codex-pets.net](https://codex-pets.net)：顶部切到「Codex Pets」即可按新上架浏览、搜索（输入关键词后点键盘「搜索」），列表显示预览图、作者和名称，点末行「加载更多」翻页。点选后下载 ZIP（仅 `pet.json` + `spritesheet.webp`），校验后解压到当前主题目录，返回「宠物形象」即可点选启用。

这类宠物按 8 列 × 9/11 行、每格 192×208 的精灵图逐帧播放，动作映射 idle / running / jumping / failed / waiting / review 等状态，预览取首帧。作品条款请查看作者页面。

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

### 鲸鱼娘的按需下载源

没有本地鲸鱼娘主题时，还可以直接点「宠物形象」中的鲸鱼娘（`whale-chan` 1.0.2）。通过此入口，插件按需从 GitHub 的固定提交读取 [theme.json](https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/theme.json)、[LICENSE](https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/d9b6cbb959841dbaedb06d42a96de50a179b1c5d/themes/whale-chan/LICENSE) 和[动画素材](https://github.com/rullerzhou-afk/clawd-on-desk/tree/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/assets)，并校验清单与许可文件的 SHA-256。素材下载地址前缀为 `https://raw.githubusercontent.com/rullerzhou-afk/clawd-on-desk/f48a5cdfefdd362cea83ee22d69ddc4247ac6950/themes/whale-chan/assets/`。此入口按需获取素材，「下载主题」则获取完整 ZIP。

## LCUpdateChecker 0.6.9

桌面浮窗改为桌面宠物，顾名思义自定义桌宠
