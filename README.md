# 截图 OCR 翻译（Windows / Qt 6）

一个常驻系统托盘的 Windows 截图翻译小工具：

- **截图翻译（文字）**：框选屏幕区域 → 百度 OCR 识别文字 → DeepL 翻译 → 结果浮窗（可复制原文 / 译文）
- **截图图片翻译（原图擦除回填）**：框选屏幕区域 → 百度图片翻译 V2.0 识别文字、擦除原文并把译文按原版式填回图片 → 译文图片**直接覆盖显示在截图原位置**（原位贴图，点击或按 Esc 关闭，右键可复制图片 / 文字）
- 无主窗口，托盘常驻，单实例运行；托盘右键菜单即可使用
- 全局快捷键可配置（文字翻译、图片翻译各一个，默认留空），支持多屏混合 DPI（125% / 150% 等）

## 下载使用

到 [Releases](../../releases) 页面下载 `screenshot-ocr-translate-v1.0.0-win64.zip`，解压后双击 `截图ocr翻译.exe` 即可（已打包 Qt 6.5.3 与 VC 运行库，无需安装其他东西）。

- 系统要求：Windows 10 / 11 64 位，可访问互联网
- 应用内不包含任何 API Key，需要自己到各家平台申请（见下文）
- 详细用法见压缩包内的 `使用说明.txt`

## 首次配置

右键托盘图标 →「设置…」，按卡片里的步骤和蓝色链接到对应网站获取凭据，填入后点“测试连接”验证：

| 功能 | 需要的凭据 | 获取位置 |
|---|---|---|
| 百度 OCR（文字翻译第 1 步） | API Key、Secret Key | [百度智能云控制台 → 文字识别 → 应用列表](https://console.bce.baidu.com/ai/#/ai/ocr/app/list) |
| 百度图片翻译 V2.0（图片翻译） | APPID、API Key | [百度翻译开放平台](https://fanyi-api.baidu.com/product/23)（开通图片翻译）→ [管理控制台 · API Key 管理](https://fanyi-api.baidu.com/manage/apiKey) |
| DeepL（文字翻译第 2 步） | API Key（`:fx` 结尾自动走免费版接口） | [DeepL API](https://www.deepl.com/zh/products/api) → 账户页 |

> 注意：百度 OCR 用的是百度智能云的文字识别应用（AK/SK），百度图片翻译用的是百度翻译开放平台的 APPID + API Key，两者不是同一套凭据。

配置保存在 `%AppData%\JieTuOCR\JieTuOCR\config.ini`，仅存于本机。

## 命令行参数

| 参数 | 作用 |
|---|---|
| `--capture` | 启动后立即进入“文字翻译”截图 |
| `--capture-image` | 启动后立即进入“图片翻译（原图擦除回填）”截图 |
| `--settings` | 启动后直接打开设置窗口 |

## 从源码构建

- 环境：Visual Studio 2022（v143，x64）+ Qt 6.5.3 msvc2019_64（含 network 模块）+ Qt VS Tools
- 打开 `截图ocr翻译.sln`，选择 `Release|x64` 或 `Debug|x64` 生成即可
- 或命令行：

```bat
msbuild 截图ocr翻译.sln -p:Configuration=Release -p:Platform=x64 -p:QtMsBuild=<你的 QtMsBuild 目录>
```

生成的可执行文件在 `x64\Release\截图ocr翻译.exe`，可用 `windeployqt` 部署运行库。

## 代码结构

| 文件 | 说明 |
|---|---|
| `main.cpp` | 入口：DPI 舍入策略、单实例锁、命令行参数 |
| `trayapp.h/.cpp` | 托盘图标、右键菜单、全局快捷键、各流程调度 |
| `overlay.h/.cpp` | 每屏一个的全屏框选遮罩、抓图与按屏 DPR 裁剪 |
| `apiclient.h/.cpp` | 百度 OCR、DeepL、百度图片翻译 V2.0 的异步请求与连通性测试 |
| `resultwindow.h/.cpp` | 文字翻译结果浮窗 |
| `pinwidget.h/.cpp` | 图片翻译：原位译文贴图 `TranslatedPin`、加载/错误提示 `TranslateTip` |
| `settingsdialog.h/.cpp` | 设置窗口（卡片式 UI、官网链接、密钥小眼睛、连接测试） |
| `config.h/.cpp` | `AppConfig` 与 INI 配置读写 |
| `globalhotkey.h/.cpp` | Windows `RegisterHotKey` 全局快捷键 |

## 使用的第三方接口

- 百度智能云 文字识别（OCR）：`https://aip.baidubce.com/rest/2.0/ocr/v1/accurate_basic`（或 `general_basic`）
- DeepL API：`https://api-free.deepl.com/v2/translate`（Key 以 `:fx` 结尾）或 `https://api.deepl.com/v2/translate`
- 百度翻译开放平台 图片翻译 V2.0：`https://fanyi-api.baidu.com/ait/api/picture/translate`（`paste=1` 整图贴合）
