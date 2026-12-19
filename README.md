# LCUpdateChecker

LiveContainer 已安装 App 更新检测插件（AltSource / GitHub / 本地源，插件内更新，桌面宠物）。

![LCUpdateChecker](assets/icon.png)

## 功能

- **更新检测**：扫描 LiveContainer 已安装的 App，按原始 bundleId 精确匹配 AltStore/SideStore 源；也可走全网 GitHub 搜索（严格筛选：名称匹配 + iOS 信号 + Release 带可安装资产，候选逐个确认绑定），或检测本地 IPA / 本地源 JSON。TG 分享安装的 App 也能反查仓库。
- **红点提示**：有更新的 App 图标右上角显示 iOS 角标式红点（或版本号胶囊），点按弹出「更新 / 查看更新详情 / 忽略此版本」。
- **插件内更新**：点更新直接在插件内下载，下载完交给 LiveContainer 安装（弹「安装新 / 覆盖」），不用跳浏览器。详情在插件内查看。
- **本体自检**：自动检查插件新版，显示更新内容，一键下载替换，重新签名重启即生效。
- **检测设置**：间隔可调（手动 / 1–24 小时），范围可切换源 / GitHub / 双开，源可增删停用，忽略列表可恢复，GitHub Token 自行填写存钥匙串并显示额度。
- **更新通知**：有更新发系统通知（手动检测也会发），带测试通知按钮看权限状态。
- **桌面宠物**：默认触发方式，点宠物打开设置。内置哆啦A梦程序绘制动态形象；可下载 Codex Pets / 鲸鱼娘动画 / 哈希仙人动画（点开全部列出，选哪个下载哪个，原生动画播放，不限缓存个数），也可自定义图片。大小、靠边透明度、靠边隐藏延迟、探头间隔均为滑杆调节（探头最左不探头）；拖拽丝滑、松手吸边、靠边虚化；有更新时黄色闪烁、本地更新红色闪烁。宠物在 LC 主页和其他 App 都显示且只一只。
- **触发方式**：桌面宠物（默认）/ 多指点按 / 多指长按 / 摇一摇，设置页只显示当前方式的设置。
- **诊断信息**：扫描、绑定、缓存与最近错误一页看清，方便反馈问题。

## 安装

1. 下载 Release 里的 `LCUpdateChecker.dylib`（单个未签名 dylib）。
2. 放进 LiveContainer 的 Tweaks 文件夹，在 LC 里点它签名并启用（或注入 LC 本体）。
3. 重启 LiveContainer，点桌面宠物打开设置。

## 构建

- 本地：`./build.sh`（需 iOS SDK）
- GitHub Actions：push 到 main 自动构建 artifact，打 `v*` tag 自动发 Release（单个未签名 dylib）

## 说明

- 依赖 LiveContainer；后台检测做不了（LC 未注册 BGTask 标识符），只做启动 / 回前台 / 手动检测。
- 插件文件统一收纳在 `Documents/LCUpdateChecker/`，下载主题可指定文件夹。

## 致谢

- 鲸鱼娘动画素材来自 [whale.clawdondesk.com](https://whale.clawdondesk.com)，作者 ZipZipPipe、上善无形、鹿鹿，CC BY-NC-SA 4.0。
- 哈希仙人动画来自 [hash-sage-art.pages.dev/progress](https://hash-sage-art.pages.dev/progress)，作者鹿鹿。
- Codex Pets 宠物来自 [codex-pets.net](https://codex-pets.net) 社区作者，点选后在线下载。
- 哆啦A梦为程序绘制的非商业同人致敬形象，角色 © 藤子·F·不二雄 / 藤子制作 / 小学馆，未打包官方素材。
