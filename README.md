# LCUpdateChecker

LiveContainer 已安装 App 更新检测插件（未签名 `dylib`）。检测已安装 App 的可用更新，在图标上显示角标，并在插件内直接下载 IPA 交给 LiveContainer 安装；同时支持检查插件本体更新。

## 功能特性

### 更新检测
- **检测 LiveContainer 已安装 App 的更新**，显示当前版本与最新版本。
- **三种检测来源**：
  - 已安装的源地址：读取 LiveContainer 已添加的 AltSource，按 `bundleId` 精确匹配版本；
  - 全网 GitHub：按 App 名称检索 GitHub Release；
  - 本地 IPA 与本地源 JSON：读取本地 IPA 文件或本地源 JSON 进行比对。
- **GitHub 严格候选筛选**：名称匹配、iOS 信号、Release 带 IPA 资产才进入候选，防止同名 App 误绑；支持逐个确认候选、全部绑定最佳候选、手动绑定与清除错绑。
- **GitHub Token 可选配置**：自行填写并保存在本机钥匙串，支持额度显示与在线验证（未填写使用匿名额度，建议填写以获得 5000 次/小时额度）。
- **结果汇总与缓存**：立即检测显示进度与结果汇总（可更新数、待确认数、耗时、异常提示），检测结果本地缓存。
- **自动检测**：支持 1/3/6/12/24 小时或手动间隔，启动、回到前台及定时触发检查（后台常驻检测受 iOS 限制不可用）。

### 角标与操作
- 应用图标右上角显示 **iOS 风格红点角标**，或切换为 **新版本号胶囊**。
- 点按角标弹出菜单：**更新** / **查看更新详情** / **忽略此版本**。
- **插件内下载并安装**：点击更新后在插件内下载 IPA，交给 LiveContainer 自动安装（由 LC 弹出「安装新的 / 覆盖」提示），不跳转网页。
- 更新详情内嵌查看 Release notes 或源更新说明，不离开插件。

### 悬浮按钮与触发
- **多指手势**：支持多指点按（2/3/4/5 指）、多指长按、摇一摇触发。
- **默认卡通悬浮按钮**：全身动态形象，包含呼吸浮动、眨眼、挥手、探头等动画；内置哆啦A梦（默认）/熊猫/橘猫/机器人/小黄鸭，并支持自定义图片地址。
- 悬浮按钮拖拽跟手、松手吸边，靠边后虚化至只剩 20% 可见宽度，并周期探头；提供大小、透明度、靠边隐藏延迟滑块参数，即时生效。
- **状态提示**：有 App 更新时卡通黄色闪烁并跳动；本地更新或本体更新时卡通红色闪烁。

### 通知与维护
- 系统更新通知与测试通知（通知挂在 LiveContainer 名下）。
- 源管理（添加额外源、停用/启用源）、忽略列表。
- 诊断信息页，记录每次检测步骤与异常原因。
- **插件本体自检**：检查本仓库（`githubdulong/LCUpdateChecker`）最新 GitHub Release 与当前版本；有更新时悬浮卡通红色闪烁，可在设置页「检查本体更新」中查看说明、下载新 `dylib`，并提示替换 Tweaks 中的旧文件后重启 LiveContainer。

## 安装

1. 下载 Releases 中的 `LCUpdateChecker.dylib`。
2. 将 `LCUpdateChecker.dylib` 放入 LiveContainer 的 **Tweaks** 文件夹。
3. 在 LiveContainer 设置中启用该 Tweak。
4. 重启 LiveContainer。

## 使用方法

- 打开 LiveContainer 设置页（按设置中「触发方式」执行，默认可通过悬浮按钮点开）进入 **LCUpdateChecker 设置**。
- 在「检测范围」中选择检测来源，填写 GitHub Token（推荐）后点「验证 Token / 额度」。
- 点「立即检测」查看进度与结果；有更新的 App 会在图标右上角出现角标。
- 点按角标：选择「更新」即可在插件内下载并交给 LC 安装；「忽略此版本」将不再提醒该版本。
- 设置页「检查本体更新」可检查并下载插件自身新版本。

## 设置说明

| 设置项 | 说明 |
| --- | --- |
| 启用更新检测 | 总开关 |
| 触发方式 | 多指点按 / 多指长按 / 摇一摇 / 悬浮按钮 |
| 触发指数 | 2 / 3（默认）/ 4 / 5 指 |
| 检测间隔 | 1 / 3 / 6 / 12 / 24 小时或手动 |
| 检测范围 | 已安装的源地址 / 全网 GitHub / 源 + GitHub 双开 |
| 本地检测（IPA/本地源） | 启用本地 IPA 与本地源 JSON 检测 |
| GitHub Token | 填写个人 Token，保存在本机钥匙串 |
| 验证 Token / 额度 | 在线验证 Token 并查询剩余额度 |
| 源管理 | 管理额外源与停用源 |
| GitHub 绑定 | 查看/确认 GitHub 候选、手动绑定、清除错绑 |
| 忽略列表 | 已忽略的 App 与版本，可一键恢复 |
| 红点样式 | 红点 / 新版本号胶囊 |
| 更新通知 | 检测到更新时发送系统通知 |
| 测试通知 | 发送一条测试通知 |
| 诊断信息 | 查看最近一次检测的详细日志 |
| 立即检测 | 立即执行一次完整检测 |
| 悬浮按钮形象 | 哆啦A梦 / 熊猫 / 橘猫 / 机器人 / 小黄鸭 / 自定义图片 |
| 自定义形象地址 | 透明 PNG 图片直链，保存后下载缓存 |
| 悬浮按钮大小 | 36–84 滑块 |
| 靠边透明度 | 10%–90% 滑块 |
| 靠边隐藏延迟 | 0–15 秒（0 = 永不靠边） |
| 悬浮按钮说明 | 悬浮按钮参数与交互说明 |
| 检查本体更新 | 检查插件自身 GitHub Release 并下载新 dylib |

## 构建

仓库提供 GitHub Actions 工作流：push 到 `main` 自动构建未签名 `LCUpdateChecker.dylib` 并上传 artifact；推送 `v*` 标签自动创建 Release 并附上 dylib。

本地构建（需要 iOS SDK）：

```bash
./build.sh
# 可用 IOS_SDK 指定 SDK 路径
IOS_SDK=/path/to/iPhoneOS.sdk ./build.sh
```

依赖框架：`UIKit`、`Foundation`、`Security`、`QuartzCore`、`CoreGraphics`、`UserNotifications`、`ImageIO` 与 `compression`。

## 注意事项

- 交付物为**未签名** `dylib`，需要自行签名或使用 LiveContainer 支持的加载方式。
- 后台常驻检测受 iOS 限制，仅在启动、回前台、定时唤醒与手动触发时检测。
- 角标依赖 `LCAppBannerRootView` 的布局 hook 与 KVC 读取 `bundleId`；LiveContainer 大版本改动可能影响角标定位，设置页更新列表始终可用。
- 通知跟随 LiveContainer 的通知权限；App 在前台时系统不显示横幅，可在后台或通知中心查看。
- 自检下载的新 dylib 保存在 LiveContainer 的 Documents 目录，需手动替换 Tweaks 文件夹中的旧文件并重启 LiveContainer 才会生效。

## License

[MIT](LICENSE)
