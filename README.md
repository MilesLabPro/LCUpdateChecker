<div align="center">
  <img width="240" height="240" src="./assets/icon.png" alt="LCUpdateChecker">
</div>

<div align="center">
  <h1><b>LCUpdateChecker</b></h1>
  <p><i>LiveContainer 已安装 App 更新检测插件 · 插件内下载安装 · 桌面宠物提醒</i></p>
</div>

<div align="center">

[![Release](https://img.shields.io/github/v/release/githubdulong/LCUpdateChecker?style=for-the-badge&label=Release&color=2F7BFF)](https://github.com/githubdulong/LCUpdateChecker/releases/latest)
[![Platform](https://img.shields.io/badge/Platform-iOS%2015%2B%20%7C%20LiveContainer-4F93FF?style=for-the-badge)](https://github.com/LiveContainer/LiveContainer)
[![License](https://img.shields.io/github/license/githubdulong/LCUpdateChecker?style=for-the-badge&label=License&color=22C55E)](./LICENSE)

</div>

<p align="center"><b>简体中文</b> · <a href="./README.en.md">English</a></p>

> **English Introduction**  
> LCUpdateChecker is a tweak for LiveContainer that detects updates for installed apps from AltSources, GitHub Releases, or local IPA/source files. It adds iOS-style icon badges, downloads IPAs inside the tweak and hands them to LiveContainer for installation, provides a draggable animated desktop pet with multi-finger triggers, and can update itself from this repository's latest GitHub Release.

## 项目简介

LCUpdateChecker 是运行在 **LiveContainer** 中的更新检测插件（Tweak，未签名 `dylib`）。它读取 LiveContainer 已安装的 App，对比 AltStore 源、GitHub Release 或本地 IPA / 本地源 JSON 中的版本，在有更新时给出图标角标、系统通知和桌面宠物提醒，并支持在插件内直接下载 IPA 交给 LiveContainer 安装。

插件同时带本体自检：检查 `githubdulong/LCUpdateChecker` 的最新 Release，发现新版本时桌面宠物会红色闪烁，可在设置里「检查本体更新」→「下载并自动替换」，点击该插件签名并重启 LiveContainer 完成升级。

## 功能特性

### 更新检测

- 检测 LiveContainer 内已安装 App 的版本更新。
- **三种检测来源**：
  - **已安装的源地址**：读取 LiveContainer 已添加的 AltSource JSON，按 `bundleId` 精确匹配版本；
  - **全网 GitHub**：按 App 名称搜索 GitHub Release，经严格筛选后匹配仓库；
  - **本地 IPA 与本地源 JSON**：读取本地 IPA 文件或本地源 JSON 进行版本对比。
- **卡片式设置页**：浅灰背景、白色大圆角分组卡片，分组标题与简短说明在卡片上方；设置按常用、可更新、检测、GitHub、桌面宠物、通知、诊断与关于分组，同类项聚类相邻；开关右对齐，检测范围与红点样式为分段选择器。
- **加强检测**：
  - **bundleId 精确反查 GitHub**：优先用真实 `bundleId` 搜索仓库描述，再逐级补充名称查询，中文 App 名也能匹配；
  - **包内链接提取仓库**：从安装包的 `Info.plist` / `LCAppInfo.plist` 链接类字段提取 `owner/repo`，链接明确时高置信自动绑定；
  - **内置五大源聚合**：默认补入 SideStore Community、AltGallery、CyPwn、Quantum Source++、WuXu 五个大源，可在设置中关闭；
  - **置信度分级**：评分 ≥100 且领先第二名 ≥25 自动绑定并本轮检测，其余进入待确认，防止同名误绑。
- **GitHub 候选严格筛选**：同时满足名称匹配、iOS 信号与 Release 带可安装资产（IPA / TIPA 等）才进入候选，避免同名 App 误绑。
- **候选绑定管理**：支持逐个确认候选、全部绑定最佳候选、手动填写 `owner/repo` 或仓库链接绑定、解除单个绑定、清除全部绑定并重新匹配。
- **GitHub Token 可选配置**：自行填写并保存在本机钥匙串，支持验证 Token 与查询剩余额度；未填写时使用匿名额度。
- **自动检测**：支持 1 / 3 / 6 / 12 / 24 小时或手动间隔，启动、回到前台与定时唤醒时检查（受 iOS 限制，无法后台常驻运行）。
- **检测进度与结果汇总**：立即检测时显示当前进度；完成后汇总可更新数量、待确认数量、耗时与异常提示。
- **结果缓存与失效**：检测结果与候选缓存保存在本机；覆盖安装新版后自动校验本地已安装版本，立即清除已过期的更新提示与角标，详情页读取实时版本。

### 更新提示自动清除

- 覆盖安装到新版本后，启动、列表刷新与角标重绘会校验已安装版本；本地版本 ≥ 缓存的 `latestVersion` 时立即移除更新项并清除红点 / 角标。
- 更新详情与角标菜单读取实时本地版本，不再显示旧缓存版本。
- 修复新版本号胶囊在 `latestVersion` 自带 `v` 前缀时显示成 `vv1.3.4` 的问题。
- 覆盖安装后若仍有短暂残留，重启 LiveContainer 或点一次「立即检测」即可刷新。

### 角标与更新操作

- 在 LiveContainer 的 App 图标右上角显示 **iOS 风格红点角标**，或切换为 **新版本号胶囊**。
- 点按角标弹出菜单：**更新** / **查看更新详情** / **忽略此版本**。
- **插件内下载并安装**：点「更新」后在插件内下载 IPA，下载完成自动交给 LiveContainer，由 LC 弹出「安装新的 / 覆盖」选择；不跳转网页。
- **内嵌更新说明**：更新详情内直接查看 Release notes 或源提供的更新说明。
- **忽略列表**：可忽略指定 App 的当前版本，之后不再提醒；支持一键恢复。

### 触发方式与桌面宠物

- **默认桌面宠物**：收起时轻点展开，再点打开设置。拖到屏幕中间可以停在原处，靠近左右边缘才会按延迟设置收起。
- **宠物形象**：可选内置哆啦A梦（默认）、自定义图片、在线获取的鲸鱼娘贴边主题，或导入本地主题。详见[桌面宠物参数](#8-桌面宠物参数)。
- **贴边主题**：按住探头，松开收回。可以在设置里开启「自动探头」或调整「空闲动作频率」。
- **状态闪烁**：有 App 更新时桌面宠物黄色闪烁；本地 IPA / 本地源更新或本体更新时红色闪烁。
- **其他触发方式**：多指点按（2 / 3 / 4 / 5 指）、多指长按、摇一摇，可在设置中切换。

### 通知与维护

- 系统更新通知与测试通知（通知挂在 LiveContainer 名下）。
- 自动检测间隔、检测范围、本地检测开关。
- 源管理：添加额外源、停用 / 启用源。
- 诊断信息页：记录每次检测步骤、候选筛选、异常与限流原因。
- **本体自检**：检查本仓库最新 GitHub Release，与当前版本比较；有更新时红色闪烁，设置页「检查本体更新」可查看说明并下载自动替换新 `dylib`。

## 依赖与致谢

<p align="center">
  <a href="https://github.com/LiveContainer/LiveContainer">
    <img src="https://avatars.githubusercontent.com/u/206676373?v=4" width="96" height="96" alt="LiveContainer">
  </a>
  <br>
  <sub>本插件以 Tweak 形式注入 LiveContainer 使用</sub>
</p>

| 项目 | 说明 |
| --- | --- |
| [LiveContainer](https://github.com/LiveContainer/LiveContainer) | **必需依赖**。LCUpdateChecker 以 Tweak（`dylib`）形式注入 LiveContainer，依赖其 Tweak 加载机制、安装弹窗与 App 列表；离开 LiveContainer 无法独立运行。 |
| [Getipa](https://github.com/sngxpro3/Getipa) | **可选参考与致谢**。感谢 Getipa 项目在 IPA 来源与更新管理思路上的参考与启发，非运行时依赖。 |

## 安装

1. 安装插件前，在 LiveContainer 设置页连续点击版本号 5 次，开启开发者设置（Developer Settings），然后打开「向 LiveContainer 加载模块」开关。插件依赖该开关加载，不开启不生效。
2. 打开 [Releases](https://github.com/githubdulong/LCUpdateChecker/releases/latest)，下载最新的 `LCUpdateChecker.dylib`。
3. 将 `LCUpdateChecker.dylib` 放入 LiveContainer 的 **Tweaks** 文件夹（可在「文件」App 的 LiveContainer 目录中找到）。
4. 回到 LiveContainer，在 Tweaks 列表中**点击该插件进行签名**。  
   **重要：必须签名后插件才会被加载，未签名不生效。**
5. 完全退出并重新启动 LiveContainer。
6. 启动后默认会出现桌面宠物，收起时先轻点展开，再点打开 LCUpdateChecker 设置。若想改用多指手势或摇一摇，可在设置页「触发方式」中切换。

> 如果 LiveContainer 的 Tweaks 列表支持开关，请同时确认 `LCUpdateChecker` 已启用。

## 升级与卸载

### 升级

- **手动升级**：下载新版 `LCUpdateChecker.dylib`，覆盖 Tweaks 文件夹中的旧文件，回到 LiveContainer 重新点击该插件签名，然后重启 LiveContainer。
- **插件内升级**：打开 LCUpdateChecker 设置 →「检查本体更新」→「下载并自动替换」。插件会覆盖 Tweaks 文件夹中的旧 `dylib`，随后在 LiveContainer 里点击该插件签名，再重启 LiveContainer 生效。

### 卸载

删除 LiveContainer 的 Tweaks 文件夹中的 `LCUpdateChecker.dylib`，然后重启 LiveContainer 即可。

## 使用说明

### 1. 打开设置

默认触发方式为**桌面宠物**，收起时先轻点展开，再点打开设置。也可以在设置里把触发方式改为：

- 多指点按（默认 3 指，可改 2 / 4 / 5 指）
- 多指长按
- 摇一摇

### 2. 选择检测范围

| 检测范围 | 行为 |
| --- | --- |
| 已安装的源地址 | 读取 LiveContainer 已添加的 AltSource，按 `bundleId` 精确匹配版本 |
| 全网 GitHub | 通过 GitHub 搜索仓库，结合名称、iOS 信号与 Release 资产筛选候选 |
| 源 + GitHub 双开 | 同时使用以上两种方式，源与 GitHub 版本可交叉验证 |

另外，「本地检测（IPA / 本地源）」开关可启用本地 IPA 与本地源 JSON 检测，与上面的检测范围独立生效。

「内置大源聚合」默认开启，会自动补入 SideStore Community、AltGallery、CyPwn、Quantum Source++、WuXu 五个源，按 `bundleId` 精确匹配零误绑；不需要时可在设置最底部「内置大源聚合」关闭。

### 3. 申请并填写 GitHub Token

未填写 Token 时使用匿名额度（约 60 次/小时）。建议填写自己的 Token，免费额度为 **5000 次/小时**（GitHub Search API 另有独立的每分钟限额）。

1. 登录 GitHub，点击右上角头像 → **Settings**。
2. 左侧最下方进入 **Developer settings** → **Personal access tokens**。
3. 选择 **Tokens (classic)** 或 **Fine-grained tokens**，点击生成新 Token。只查询公开仓库时无需勾选额外权限；生成后复制 Token。
4. 打开 LCUpdateChecker 设置 →「GitHub Token」，粘贴并保存。
5. 点「验证 Token / 额度」确认 Token 可用并查看剩余额度。

Token 只保存在本机钥匙串（Keychain）中，仅用于向 GitHub API 发起请求。

### 4. 检测与查看结果

- 点「立即检测」执行一次完整检测，设置页顶部行会显示实时进度（扫描 App、查询源、搜索 GitHub 等）。
- 检测完成后显示结果汇总：可更新数量、待确认候选数量、耗时、异常或限流提示。
- LiveContainer 的 App 图标右上角出现角标；设置页「可更新」分区也会列出当前可更新的 App 与版本。
- 点按角标弹出菜单：
  - **更新**：在插件内下载 IPA 并交给 LiveContainer 安装；
  - **查看更新详情**：查看当前版本 → 新版本、来源与内嵌更新说明；
  - **忽略此版本**：不再提示该 App 的当前版本。

### 5. GitHub 候选与绑定

GitHub 搜索可能遇到同名 App。插件会优先用 `bundleId` 精确反查仓库，并从包内 `Info.plist` / `LCAppInfo.plist` 提取仓库链接；候选按置信度分级：高置信自动绑定并本轮检测，低置信留在待确认。候选列表只保留通过「名称匹配 + iOS 信号 + Release 带可安装资产」严格过滤的仓库：

- 进入设置 →「GitHub 绑定」，逐条查看候选仓库（显示仓库名、星标、最新版本与描述），点选正确仓库即完成绑定并重新检测。
- **全部绑定最佳候选**：对所有待确认候选，只绑定通过严格过滤的最佳候选。
- **手动绑定**：选择 App 后填写 `owner/repo` 或 GitHub 仓库链接。
- **清除全部绑定并重新匹配**：解除所有绑定（含手动绑定）并清空候选缓存，然后重新检测。
- 已绑定列表中点按可解除单个绑定或打开对应 GitHub 仓库。
- 若本地版本与候选仓库最新版本跨度异常，界面会显示 ⚠️ 提示，请核对来源后再绑定。

### 6. 插件内更新与 LC 安装

点击角标菜单的「更新」或详情页右上角「更新」后：

1. 插件在应用内下载 IPA，显示下载进度；失败会自动重试。
2. 下载完成自动交给 LiveContainer，LC 会弹出「安装新的 / 覆盖已有」提示。
3. 安装由 LiveContainer 完成，全程不跳转浏览器。

如果 Release 资产不是 IPA（例如 zip / deb / 插件包），插件会提示无法直接安装，需要手动处理。

### 7. 本体自检更新

LCUpdateChecker 会检查 `githubdulong/LCUpdateChecker` 的 GitHub Release 最新版本：

- 检测到本体有新版本时，桌面宠物红色闪烁。
- 设置页 →「检查本体更新」显示当前版本 → 最新版本，可查看更新说明、执行「下载并自动替换」或重新检查。
- 下载后会自动覆盖 Tweaks 文件夹中的 `LCUpdateChecker.dylib`，在 LiveContainer 里点击该插件签名并重启 LiveContainer 后生效。

### 8. 桌面宠物参数

将「触发方式」设为「桌面宠物」，打开「宠物形象」。可选择内置形象，点「自定义图片」填写 PNG / JPG 图片直链（≤5 MB），或点鲸鱼娘在线获取完整主题。

**直接下载（0.7.0 起）**：进入「宠物形象」→「下载主题」，顶部可切换两个来源：「Clawd 官方」查看官方目录的预览、版本、大小和许可；「Codex Pets」浏览 [codex-pets.net](https://codex-pets.net)，按新上架分页、可搜索，列表显示预览图、名称和作者。点选即可下载，下载中可查看进度或取消。校验通过后，插件会把 ZIP 解压到当前主题目录并自动扫描。返回「宠物形象」点选启用。若已有同名文件夹，请先移走旧文件夹；下载失败后可重新点选。

当前播放器支持带贴边模式的 PNG、APNG 和 WebP 主题。官方目录中的鲸鱼娘和哈希仙人可被识别；机器猫、克码人生和元气 Clawd 的当前版本使用 SVG，下载后显示「暂不可用」。内置哆啦A梦不受影响。使用主题前请查看相应许可。

Codex Pets 的宠物是 8 列 × 9/11 行的 `spritesheet.webp`（每格 192×208，配 `pet.json`），由插件直接切帧播放并映射到待机、运行、提示、错误等状态；同样解压到当前主题目录，点选即可切换。

**手动添加本地主题**：解压主题文件夹 → 拷进 `Documents/pets` → 打开设置，在「宠物形象」里点选。

1. 从 [Clawd on Desk 官方清单](https://raw.githubusercontent.com/rullerzhou-afk/clawd-themes/main/catalog-v1.json) 的 `archive.url` 下载许可允许且支持贴边模式的主题 ZIP，或准备自己的主题。可在[发版记录](RELEASE_NOTES.md)查看下载和预览链接。
2. 在 LiveContainer 的 `Documents` 下创建或打开 `pets`。每个主题放一个子目录，例如 `pets/whale-chan/theme.json` 和 `pets/whale-chan/assets/`。如果清单声明了主题 ID，目录名应与该 ID 一致。
3. 重新进入「宠物形象」，插件会自动扫描并列出合规主题。点选即启用，无需修改代码或重新安装。若未显示，请检查是否多套了一层文件夹，以及 `miniMode.supported` 是否为 `true`、`idle` 和 `mini-idle` 素材是否齐全。

也可以在「宠物形象」→「存储」→「主题目录」中用系统文件夹选择器指定其他上级目录。选包含各主题文件夹的目录，例如 `pets`，不要选里面的 `whale-chan`。「缓存目录」用于下载资源，清理下载缓存会保留本地主题。

- **桌面宠物大小**：24–120 滑块（默认 85）
- **靠边透明度**：10%–90% 滑块，决定靠边虚化后的不透明度（默认 20%）
- **靠边隐藏延迟**：0–60 秒滑块，0 表示不隐藏（默认 10 秒）
- 拖拽时桌面宠物会放大并随速度倾斜；松手后自动吸边，靠边保留约 40% 可见宽度，每隔约 5 秒探头滑出，点按或拖出恢复完整显示。
- 有更新时黄色闪烁，本地更新或本体更新时红色闪烁。

### 9. 通知与诊断

- 打开「更新通知」时会申请系统通知权限。如果未授权，可在 iOS 设置 → LiveContainer → 通知中开启。插件前台运行时系统不显示横幅，通知会进入通知中心。
- 「测试通知」会安排一条 3 秒后的测试通知，用于确认通知通道是否正常。
- 「诊断信息」展示最近一次检测的详细步骤、候选筛选、错误与限流原因；遇到问题时先看这里。

## 设置项一览

| 设置项 | 说明 |
| --- | --- |
| 启用更新检测 | 总开关 |
| 触发方式 | 多指点按 / 多指长按 / 摇一摇 / 桌面宠物（默认） |
| 触发指数 | 2 / 3（默认）/ 4 / 5 指 |
| 检测间隔 | 1 / 3 / 6 / 12 / 24 小时或手动 |
| 检测范围 | 已安装的源地址 / 全网 GitHub / 源 + GitHub 双开 |
| 本地检测（IPA/本地源） | 启用本地 IPA 与本地源 JSON 检测 |
| GitHub Token | 填写个人 Token，保存在本机钥匙串 |
| 验证 Token / 额度 | 验证 Token 并查询剩余 API 额度 |
| 源管理 | 管理额外源与停用源 |
| GitHub 绑定 | 确认候选、全部绑定、手动绑定、清除错绑 |
| 忽略列表 | 查看已忽略版本并一键恢复 |
| 红点样式 | 红点 / 新版本号胶囊 |
| 更新通知 | 检测到更新时发送系统通知 |
| 测试通知 | 安排一条测试通知 |
| 诊断信息 | 查看最近一次检测日志 |
| 立即检测 | 立即执行一次完整检测 |
| 宠物形象 | 内置哆啦A梦、自定义图片、鲸鱼娘及本地主题 |
| 宠物形象 → 下载主题 | 浏览 Clawd 官方目录与 Codex Pets（codex-pets.net），下载并自动解压到当前主题目录 |
| 宠物形象 → 存储 | 选择主题目录、缓存目录或清理下载缓存 |
| 桌面宠物大小 | 24–120 滑块 |
| 靠边后透明度 | 10%–90% 滑块 |
| 靠边隐藏延迟 | 0–60 秒滑块（0 = 不隐藏） |
| 自动探头 / 空闲动作频率 | 仅贴边主题生效，频率可选低、中、高 |
| 怎么用 | 桌面宠物交互说明 |
| 检查本体更新 | 检查并下载插件自身新版本 |
| 内置大源聚合 | 默认开启，聚合 SideStore Community / AltGallery / CyPwn / Quantum Source++ / WuXu 五个源，可关闭 |

## 常见问题（FAQ）

### 启动闪退 / 提示安全模式怎么办？

插件带有启动保护：如果上一次初始化没有完成（闪退、被强杀或异常退出），再次打开 LiveContainer 时会自动进入**安全模式**，跳过 hook 与自动检测，只保留基础手势，避免反复崩溃。处理方式：

1. 完全退出 LiveContainer，再重新打开一次，通常会恢复正常模式。
2. 若仍异常，检查设置页「诊断信息」或 LiveContainer Documents 下的 `LCUC.log`，确认是哪个 hook / 步骤出错。
3. 仍无法恢复时，先删除 Tweaks 中的 `LCUpdateChecker.dylib` 重启 LC 确认系统正常，再重新放入并签名。

### 提示 GitHub 搜索限额 / 检测很慢怎么办？

GitHub 的仓库搜索接口有**单独的限额**（约 30 次/分钟），与普通 API 额度分开计算。匿名访问还会受 60 次/小时的总限额限制。插件遇到限流会使用缓存并继续已有结果，诊断信息中会标注「搜索限额 / 已节流缓存」。

- 填写自己的 GitHub Token 可将普通 API 额度提高到 5000 次/小时；
- 降低检测频率，避免短时间内反复点「立即检测」；
- 优先使用「已安装的源地址」模式，必要时再开启全网 GitHub；
- 等待一段时间后重试。

### 同名 App 绑定错了怎么办？

进入设置 →「GitHub 绑定」：

1. 在「已绑定」列表点按错误项，选择「解除绑定」；
2. 或直接使用「清除全部绑定并重新匹配」（会清空全部绑定和候选缓存并重新检测）；
3. 重新检测后，在「待确认候选」中逐个核对仓库名、星标与描述，点选正确仓库；
4. 候选都不对时使用「手动绑定」，填写正确的 `owner/repo`；
5. 如果候选仓库最新版本与本地版本跨度异常，界面会出现 ⚠️ 提示，请先打开仓库确认再绑定。

### 下载失败如何排查？

- 插件会自动重试 2 次；仍失败时先确认该 Release 是否提供 `.ipa` / `.tipa` 资产；
- 检查网络与代理是否能访问 `github.com` 与 `objects.githubusercontent.com`；
- 确认设备剩余存储空间充足；
- 若提示「下载内容不是有效的 IPA」，通常是源地址失效或返回了网页 / 错误页，重新检测或改用手动绑定；
- 安装阶段由 LiveContainer 处理，若 LC 未弹安装提示，检查 LiveContainer 是否正常运行以及是否支持 `livecontainer://install`。

### 覆盖安装新版后还显示更新 / 红点怎么办？

安装新版后，插件会校验已安装版本并立即清除过期更新提示与角标。若界面仍有短暂残留，重启 LiveContainer 或点一次「立即检测」即可；仍不消失则查看「诊断信息」确认读到的本地版本。

### 红点 / 角标不显示怎么办？

1. 先确认设置页「可更新」列表里确实有更新；有更新才显示角标。
2. 检查「红点样式」是否选成了新版本号胶囊，以及该 App 是否在「忽略列表」中。
3. 打开「诊断信息」查看是否出现 `banner class=NOT FOUND` 或 badge hook 失败：角标依赖 LiveContainer 的 `LCAppBannerRootView` 布局 hook，LiveContainer 大版本升级后类名或层级可能变化。
4. 角标异常时仍可通过设置页的「可更新」列表进入更新；请把诊断信息反馈到 Issues 以便适配新版 LiveContainer。

## 构建

仓库提供 GitHub Actions 工作流：push 到 `main` 自动构建未签名 `LCUpdateChecker.dylib` 并上传 artifact；推送 `v*` 标签自动创建 Release 并附上 dylib。

本地构建（需要 iOS SDK）：

```bash
./build.sh
# 可用 IOS_SDK 指定 SDK 路径
IOS_SDK=/path/to/iPhoneOS.sdk ./build.sh
```

依赖框架：`UIKit`、`Foundation`、`Security`、`QuartzCore`、`CoreGraphics`、`UserNotifications`、`ImageIO`、`AVFoundation`、`CoreMedia` 与 `compression`。

## 注意事项

- 交付物为**未签名** `dylib`，安装到 LiveContainer 后必须点击插件完成签名，否则不会加载。
- 后台常驻检测受 iOS 限制，仅在启动、回前台、定时唤醒与手动触发时检测。
- 角标依赖 LiveContainer 的 `LCAppBannerRootView` 布局 hook 与 KVC 读取 `bundleId`；LiveContainer 大版本更新可能影响角标定位，设置页更新列表始终可用。
- 通知跟随 LiveContainer 的通知权限；插件在前台时系统不显示横幅，可在后台或通知中心查看。
- 本体自检下载的新 dylib 会自动替换 Tweaks 中的旧文件，点击该插件签名并重启 LiveContainer 后生效。
- 请仅将本插件用于你信任的源与 GitHub 仓库；全网 GitHub 搜索可能返回同名或非目标仓库，绑定前请核对。

## 致谢

- 鲸鱼娘（Whale-chan）完整贴边主题：动画、特效与整理文字由鹿鹿（[rullerzhou-afk](https://github.com/rullerzhou-afk)）在有权授权范围内按 [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/deed.zh-hans) 许可发布（仅限非商业使用，相同方式共享）；原始参考素材署名 [ZipZipPipe](https://space.bilibili.com/4168597)、[上善无形](https://space.bilibili.com/4456176)，上游项目 [Neko3000/deepseek-whalechan](https://github.com/Neko3000/deepseek-whalechan)，主题来源 `rullerzhou-afk/clawd-on-desk` & `rullerzhou-afk/clawd-themes`。本插件非商业按需下载缓存原始透明动画，未打包主题素材，与 DeepSeek 无关联且未获其背书。
- 哆啦A梦为程序绘制的非商业同人致敬形象，角色 © 藤子·F·不二雄 / 藤子制作 / 小学馆，未打包官方素材。
- [LiveContainer](https://github.com/LiveContainer/LiveContainer)：提供 Tweak 加载与 App 安装能力。
- [Getipa](https://github.com/sngxpro3/Getipa)：参考项目。
- 所有为 LiveContainer 生态做出贡献的开发者。

## License

[MIT](LICENSE)
