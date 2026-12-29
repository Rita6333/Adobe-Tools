<div align="center">

<img src="./docs/logo.png" alt="Adobe Tools" width="72" />

# Adobe Tools

拦截 Adobe 联网和正版校验弹窗的小工具，支持 Windows 和 macOS，兼容普通插件与 AI 插件。

[![Author](https://img.shields.io/badge/author-RITA-059669?style=flat-square&labelColor=111827&logo=github&logoColor=white)](https://github.com/Rita6333/Adobe-Tools)
[![Release](https://img.shields.io/github/v/release/Rita6333/Adobe-Tools?style=flat-square&labelColor=111827&color=059669&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0id2hpdGUiPjxwYXRoIGQ9Ik0yMS40MSAxMS41OGwtOS05QzEyLjA1IDIuMjIgMTEuNTUgMiAxMSAySDRjLTEuMSAwLTIgLjktMiAydjdjMCAuNTUuMjIgMS4wNS41OSAxLjQybDkgOWMuMzYuMzYuODYuNTggMS40MS41OHMxLjA1LS4yMiAxLjQxLS41OWw3LTdjLjM3LS4zNi41OS0uODYuNTktMS40MXMtLjIzLTEuMDYtLjU5LTEuNDJ6TTUuNSA3QzQuNjcgNyA0IDYuMzMgNCA1LjVTNC42NyA0IDUuNSA0IDcgNC42NyA3IDUuNSA2LjMzIDcgNS41IDd6Ii8%2BPC9zdmc%2B)](https://github.com/Rita6333/Adobe-Tools/releases)
[![Windows](https://img.shields.io/badge/Windows-10%2F11_x64-059669?style=flat-square&labelColor=111827&logo=data%3Aimage%2Fsvg%2Bxml%3Bbase64%2CPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHZpZXdCb3g9IjAgMCAyNCAyNCIgZmlsbD0id2hpdGUiPjxwYXRoIGQ9Ik0yIDNoOXY5SDJWM3ptMTEgMGg5djloLTlWM3pNMiAxNGg5djdIMnYtN3ptMTEgMGg5djdoLTl2LTd6Ii8%2BPC9zdmc%2B)](#使用方式)
[![macOS](https://img.shields.io/badge/macOS-11%2B_Universal-059669?style=flat-square&labelColor=111827&logo=apple&logoColor=white)](#使用方式)

</div>

<p align="center">
  <img src="./docs/preview-light.png" alt="Windows 浅色界面" width="49%" />
  <img src="./docs/preview-dark.png" alt="Windows 深色界面" width="49%" />
</p>
<p align="center">
  <img src="./docs/macos-ai-plugin-overview.png" alt="macOS 原生窗口栏 - 插件兼容模式" width="49%" />
  <img src="./docs/macos-ai-plugin-mihomo.png" alt="macOS 深色原生窗口栏 - Mihomo 防侧漏规则集" width="49%" />
</p>

## 下载

直接去 [Releases](https://github.com/Rita6333/Adobe-Tools/releases) 下载对应系统的安装包即可：

- **Windows**：`Adobe.Tools.exe`（单文件，免安装，双击直接用）
- **macOS**：`Adobe-Tools-macOS-Universal.pkg`（推荐，直接装进「应用程序」）或 `.dmg`（直接从镜像里打开也会自动复制到 `/Applications`，重启不会消失，支持 Apple Silicon 与 Intel）

## 使用方式

1. 打开 `Adobe Tools`，按系统提示授权管理员权限（修改防火墙、hosts 与正版组件需要管理员权限）。
2. 在首页右上角按需选择模式：
   - 不用任何联网插件、纯离线使用 → 选 **彻底断网**
   - 需要使用 **AI 插件** 或 **需要联网的普通插件（CEP/UXP 面板、素材库、字体等）** → 选 **AI 插件兼容**
3. 点 **开启三层断网拦截 / 开启 AI 插件兼容防弹窗**，然后重启正在运行的 Adobe 软件即可生效。
4. 如果 Adobe 装在非默认路径（例如 D 盘、外接硬盘或其他自定义目录），直接拖入文件夹或点 **+ 自定义目录** 附加扫描后再应用。
5. 随时可点 **还原全部改动** 按原状完整恢复；遇到异常断网可点底栏 **网络急救** 一键排错。

## 两种拦截模式与插件兼容性

首页顶部可随时在两种模式之间切换，且**普通插件和 AI 插件均支持**：

| 插件类型 | 典型示例 | 彻底断网模式 | AI 插件兼容模式 |
| :--- | :--- | :---: | :---: |
| **普通本地 / 离线插件** | PS 滤镜、磨皮、DR5、Nik Collection、Portraiture、Camera Raw；PR/AE 的 Red Giant、Sapphire、Boris FX、Twixtor、Element 3D、转场/字幕/LUT | ✅ 正常使用 | ✅ 正常使用 |
| **需要联网的普通插件** | CEP/UXP 扩展面板、AEJuice、Motion Bro、Mister Horse、花瓣/站酷/稿定素材库、字体同步、在线授权脚本、本地 `127.0.0.1` 通信插件 | ❌ 可能提示无网络 | ✅ 正常使用 |
| **AI 插件 / 官方 AI 服务** | StartAI、ComfyUI、Stable Diffusion、Retouch4me、像素蛋糕、绘世、Topaz、Liblib、神经滤镜、**Camera Raw AI 选区模型（主体/天空/人物/背景）** 等 | ❌ 无法联网 | ✅ 正常使用 |

1. **彻底断网模式**（纯离线使用）
   - 防火墙拦截全部扫描到的 Adobe 主程序与后台组件，hosts 写入完整 120 条（+ 可选云端 7,500+ 库）域名，并停用后台校验服务与 `AdobeGCClient`。
2. **AI 插件兼容模式**（兼容所有联网插件：AI 插件 + 普通联网插件）
   - **放行主程序与插件引擎**：防火墙只拦截 `AdobeGCClient`、`adobe_licensing_wf`、`AGSService`、`CCXProcess`、`CoreSync` 等后台正版校验/遥测组件，**不拦截** `Photoshop`、`Premiere Pro`、`After Effects`、`Illustrator`、`Acrobat` 等主程序与 `CEPHtmlEngine` 插件宿主进程。
   - **Hosts 精准防弹窗**：保留 `adobelogin.com`、`adobe.io` 根域以及 Camera Raw AI 模型分发/API 节点（`cc-cdn.adobe.com`、`ccd.storage.adobe.io`、`cdn-ffc.oobesaas.adobe.com`、`ffc-static-cdn.oobesaas.adobe.com`、`crs.cr.adobe.com`、`cc-api-data.adobe.io` 等，兼容登录 / 神经滤镜 / Camera Raw AI 选区模型 / 云端插件接口），同时精准拦截 `adobegenuine.com`、`lcs-cops.adobe.io`、`lcs-ulecs.adobe.io`、48 个动态 `*.adobe.io` 弹窗节点及云端 7,500+ `*.adobestats.io` 节点。
   - **推荐操作**：切到「AI 插件兼容」后，先去「域名」页点一次 **同步云端防弹窗库**，再回首页点击应用并重启 PS/PR。

## 具体改了系统哪些地方

工具只动下面三处，每次修改前都会记录原始状态，还原时不会碰你的其他配置：

1. **防火墙拦截（严格防误伤机制）**
   - **Windows**：自动扫描全部本地盘符（`C:`–`Z:`）、注册表卸载项与 `App Paths` 里的 Adobe 安装目录，给目标 `.exe` 建立出站 + 入站阻止规则，统一归在 `Zaka Adobe Block` 组下。内置严格路径与程序白名单保护，绝不拦截系统目录、浏览器、代理软件或常用运行环境，写入前二次校验程序路径，杜绝全机断网。
   - **macOS**：扫描 `/Applications` 与用户应用目录下的 Adobe `.app`，通过系统 `socketfilterfw` 加入拦截列表（不改动全局 DNS、不强制改写防火墙总开关，不影响正常上网）。
2. **hosts 屏蔽 + 云端防弹窗库**
   - 内置 120 个激活、PR/CC 许可、Genuine 正版校验与动态 `*.adobe.io` 弹窗域名，以紧凑格式写入系统 hosts 末尾带起止标记的独立区块（自动兼容 UTF-8 / UTF-16LE 与只读/隐藏属性，自动跳过 `localhost` 防止误拦）并备份原始 hosts。
   - 在「域名」页支持一键 **同步云端防弹窗库**（拉取 `a-dove-is-dumb` 最新 7,500+ 动态列表，自动走 GitHub 加速代理且严格只保留 Adobe 域名）。
3. **后台校验服务、正版组件与开机守护**
   - **Windows**：通过原生 Win32 API 毫秒级结束正在运行的正版/许可校验进程，停用 `AGSService`、`AGMService`、`AdobeARMservice` 等后台服务与计划任务，并可逆备份禁用 `AdobeGCClient` 与 `AdobeGCData` 缓存目录（不碰 `SLStore` 离线激活）；还原时按首次记录原样恢复（多次应用也不会覆盖原始状态）。
   - **macOS**：卸载并禁用所有 Adobe LaunchAgents/LaunchDaemons，将 `AdobeGCClient`、`Adobe Desktop Common/AGS` 与 `/Users/Shared/AdobeGCData` 备份并加不可变锁（`uchg`），禁用特权修复助手，同时安装温和开机守护 LaunchDaemon；点击「还原全部改动」即可完整解锁并恢复原状。

不想动 hosts 或服务的话，在首页对应卡片右上角把开关关掉即可。

## 代理防侧漏（Mihomo / Clash）

平时开了代理工具的 **TUN 模式**、**Fake-IP** 或 **系统代理** 时，部分流量会直接从代理内核走，可能绕过系统 `hosts` 和本机进程防火墙导致侧漏弹窗。

在 **「域名 → Mihomo / Clash 防侧漏规则集」** 中可直接预览并导出包含本机扫描进程的规则文件，**自动同步当前模式**（选了「AI 插件兼容」时导出的规则也会放行主程序、`CEPHtmlEngine` 及登录根域）；若直接订阅仓库规则集，把下面片段加到 Mihomo 配置最前面即可：

```yaml
dns:
  use-system-hosts: true

rule-providers:
  adobe-block:
    type: http
    behavior: classical
    format: yaml
    url: "https://raw.githubusercontent.com/Rita6333/Adobe-Tools/main/rules/mihomo/adobe-block.yaml"
    path: ./ruleset/adobe-block.yaml
    interval: 86400

rules:
  - RULE-SET,adobe-block,REJECT-DROP
```

仓库 `rules/mihomo/` 下同时提供了 `adobe-block.yaml`（`classical` 含域名与进程名）、`adobe-domain.yaml`（`domain` 格式）和 `adobe-block.list`（纯文本格式），按需引用即可。

## 自动更新与 GitHub 下载加速

软件在「自动更新」弹窗中内置 **GitHub 加速代理引擎**（15 个实测可用的加速镜像 + GitHub 直连 + 自定义 HTTPS 镜像），支持 **自动优选最快节点**、**一键并发测速**（实测真实文件内容与毫秒延迟，自动剔除失效或伪装页）、**手动点选节点** 与 **失败自动顺延切换**：

- **软件自动更新**：即使 `api.github.com` 不可达或触发 403/429 频率限制，也能自动通过加速镜像发现最新 Release 并高速下载；更新前强制核对 PE 结构与 `SHA256SUMS.txt` 完整性校验，Windows 校验通过后自动替换重启，macOS 下载至 `~/Downloads` 自动打开安装程序。
- **云端防弹窗域名库同步**：拉取 `a-dove-is-dumb` 7,500+ 动态防弹窗域名时自动优先走 GitHub 加速通道。

## 网络急救与 Camera Raw 模型修复

- **网络急救**：如果之前用过其他断网脚本或旧版本导致网络异常、杀软/防火墙默认出站被改成了阻止、或 macOS 残留 `/etc/resolver` 冲突，点击首页底栏 **网络急救** 即可一键检查并清理异常防火墙规则、恢复默认出站策略、校验 hosts 完整性并刷新系统 DNS 缓存。
- **ACR 修复（Camera Raw AI 选区模型）**：当 Camera Raw 提示“无法下载 AI 选区模型”或下载卡在 99% 时，先关闭 Photoshop / Bridge / Lightroom，点击底栏 **ACR修复**（或执行命令行 `repair-acr-models`），工具会将可能损坏的本地 `ModelZoo` 缓存目录安全重命名备份（可随时恢复），自动校验并刷新「AI 插件兼容」模式 hosts 放行规则与 DNS 缓存。

## 命令行用法（Windows）

`Adobe Tools.exe` 带参数运行会走命令行模式，不弹窗口：

```powershell
# 应用（彻底断网 / AI 插件兼容）/ 查看状态 / 网络急救 / Camera Raw 模型修复 / 还原
& '.\Adobe Tools.exe' apply
& '.\Adobe Tools.exe' apply-ai
& '.\Adobe Tools.exe' status
& '.\Adobe Tools.exe' repair-network
& '.\Adobe Tools.exe' repair-acr-models
& '.\Adobe Tools.exe' revert

# 带上自定义目录启动界面
& '.\Adobe Tools.exe' "D:\Adobe"

# 检查更新 / 通过加速代理更新 / 并发测速 GitHub 加速节点
& '.\Adobe Tools.exe' check-update
& '.\Adobe Tools.exe' update
& '.\Adobe Tools.exe' speedtest-proxies

# 同步云端最新防弹窗域名库（自动走 GitHub 加速代理，严格仅保留 Adobe 域名）
& '.\Adobe Tools.exe' sync-domains

# 导出 Mihomo 防侧漏规则集（彻底断网 / AI 插件兼容模式）
& '.\Adobe Tools.exe' export-mihomo
& '.\Adobe Tools.exe' export-mihomo-ai

# 运行内置 27 项自检（hosts + 自动更新 + GitHub 代理 + Mihomo + 防断网 + AI 模式 + 状态持久化 + ACR 模型修复 + 错误日志 + 第三方插件防误伤）
& '.\Adobe Tools.exe' selftest

# 查看持久化错误日志路径与最近记录
& '.\Adobe Tools.exe' error-log
```

## 自己编译

Windows 需要 VS 2022（Build Tools / Community / Enterprise 均可）和 Windows 10/11 SDK，在根目录执行：

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

macOS 需要 Xcode Command Line Tools，在根目录执行：

```bash
chmod +x macos/build-macos.sh
./macos/build-macos.sh
```

打包产物会输出到 `dist/macos/`（包含 `.app`、`.dmg` 和 `.pkg`）。推送 `v*` 标签到 GitHub 会自动触发 `.github/workflows/release.yml` 编译双端并发布 Release。

## 目录结构

```text
.
├── Adobe Tools.exe              Windows 单文件主程序
├── adobe-domains.txt            自定义追加屏蔽域名
├── build.ps1                    Windows 编译脚本
├── src/
│   ├── main.cpp                 Windows C++17 主程序（Win32 + WebView2）
│   ├── ui.html                  Windows / macOS 共用的前端页面
│   ├── resource.rc              图标、版本信息与内嵌页面资源
│   ├── app.manifest             UAC 提权与高 DPI 清单
│   └── webview2/                WebView2 头文件和静态库
├── macos/
│   ├── main.mm                  macOS Objective-C++ 主程序（Cocoa 原生窗口 + WKWebView）
│   └── build-macos.sh           macOS Universal 打包脚本
├── docs/                        图标和 Windows / macOS 界面截图
├── rules/mihomo/                Mihomo / Clash 防侧漏订阅规则集
└── .github/workflows/
    └── release.yml              打 tag 自动构建并发布 Release
```

## 本地备份、配置与错误日志位置

- **Windows**：`C:\ProgramData\ZakaAdobeNetworkBlock\`（包含 `hosts.original`、`state.json`、`cloud-domains.txt`、`mode.txt`、`update-config.json`、WebView2 缓存以及 `logs\error.log` 持久化错误日志，不可写时自动回退至 `%LOCALAPPDATA%\AdobeTools\logs\error.log`；可在软件底栏点「状态目录」或在日志抽屉中点「打开错误日志」直接查看）
- **macOS**：`/usr/local/var/zaka-adobe-block/` 与 `~/Library/Application Support/AdobeTools/`（持久化错误日志位于 `~/Library/Application Support/AdobeTools/logs/error.log`，超过 2 MB 自动轮转为 `error.log.1`）

## 常见问题

- **普通插件（非 AI 插件）还能正常用吗？**
  - 纯离线本地插件（滤镜、磨皮、转场、LUT、Red Giant、Sapphire、Element 3D 等）在两种模式下都能正常用；如果是需要联网加载素材或授权的普通扩展面板（CEP/UXP、AEJuice、Motion Bro 等），切到 **「AI 插件兼容」** 模式即可全部正常联网。
- **Camera Raw 无法下载 AI 选区模型（主体 / 天空 / 人物 / 背景）或卡在 99% 怎么办？**
  - 先确保右上角已切换到 **「AI 插件兼容」** 模式并点一次应用（如果启用了 Mihomo/Clash 代理防侧漏，请从「域名 → Mihomo 防侧漏规则集」重新导出 AI 插件兼容模式规则，避免拦截 `Photoshop.exe`、`oobesaas.adobe.com`、`cr.adobe.com` 与 `adobe.io`）。
  - 完全退出 Photoshop / Bridge / Lightroom，点击首页底栏 **「ACR修复」** 安全备份并重置损坏的本地 `ModelZoo` 模型缓存目录（Windows：`%APPDATA%\Adobe\CameraRaw\ModelZoo`，macOS：`~/Library/Application Support/Adobe/CameraRaw/ModelZoo`）。
  - 重新打开 Photoshop 进入 Camera Raw，点击右上角 **`...` →「AI 模型下载...」**（国内直连若超时或卡 99%，建议配合稳定代理并反复点击暂停/继续触发续传）。
- **还原改动后，新版像素蛋糕（PixCake）偶尔打不开、后台有残留进程怎么办？**
  - 先用任务管理器（Windows）或活动监视器（macOS）彻底结束所有残留的 `PixCake` / `像素蛋糕` 后台进程再重新打开（一般无需重启电脑）。新版工具已内置保护第三方插件目录（`Plug-ins` / `CEP` / `UXP`）与 `PixCake` 进程不被误拦，同时修复了 Windows hosts 写入 `::1` 污染 IPv6 本地回环及 macOS 防火墙自定义路径漏解封的问题；若之前使用旧版导致异常，点一次底栏 **「网络急救」** 即可自动清理修复。
- **AI 插件或扩展面板提示“无网络”怎么办？**
  - 在首页右上角切换到 **「AI 插件兼容」**，去「域名」页同步一次云端防弹窗库，再回首页点应用并重启 PS/PR/AE；若仍异常可点底栏 **「网络急救」**。
- **Adobe 更新完又开始弹窗？**
  - 新版本可能多了新进程或改了目录名，打开软件点一次「重新应用拦截」即可（建议同时同步云端防弹窗库），重复点击不会叠加重复规则。
- **更新下载太慢或提示 GitHub API 限流？**
  - 点左上角版本号打开「自动更新」窗口，点击 **GitHub 加速代理 → 测速**，软件会自动选出当前网络最快的加速节点；也可填入自建 HTTPS 镜像地址。
- **macOS 双击 `.dmg` 打开后，重启电脑软件不见了？**
  - 优先使用 `.pkg` 安装包直接安装到 `/Applications`；v2.2.1 起直接从 `.dmg` 运行也会自动复制到 `/Applications/Adobe Tools.app` 并去除隔离属性。
- **提示防火墙服务未运行 / hosts 写不进去？**
  - 通常是 360、火绒这类安全软件接管了系统防火墙，或锁定了 hosts 权限。临时放行后再试，或在代理软件中启用本工具提供的 Mihomo 防侧漏规则。
- **第一次打开 Windows 报 SmartScreen 警告？**
  - 个人开源工具未购买商业代码签名证书，点「更多信息 → 仍要运行」即可。
- **微软商店版 Adobe 扫不到？**
  - 商店版装在受保护的 `WindowsApps` 目录里，常规安装包与 Creative Cloud 安装的版本不受影响。
