# SD LoRA Manager

**简体中文** · [English](README.en.md)

SD LoRA Manager 是一个 Windows 桌面应用，用来整理本地 Stable Diffusion 模型、查找用它们生成的图片，以及复用提示词。选中一个 LoRA 或 Checkpoint，就能在详情页查看触发词、预览图和个人备注，再打开本地图库，找回某次生成使用的提示词和参数。浏览模型和已有图片时，WebUI 和 ComfyUI 都可以保持关闭。

![模型库主页，展示模型封面与作者、标签筛选](readme/cover.jpg)

## 第一次使用

1. 从 [GitHub Releases](https://github.com/hanbinhsh/SD-LoRA-Manager/releases) 下载 Windows 发行版，放在可写目录中，运行应用。
2. 进入 **设置 → 路径**，添加模型目录和图片输出目录。例如，WebUI 可以选 `models/Lora`、`models/Stable-diffusion` 和 `outputs`，ComfyUI 可以选 `models/loras`、`models/checkpoints` 和 `output`。文件按日期或类别存放在子目录时，在 **设置 → 扫描与解析** 中启用相应的递归扫描。
3. 打开模型库，选中一个模型，点击详情页中的**图库**查看匹配的本地返图。也可以直接打开全局图库，按标签查找图片。
4. 如需英文界面，在 **设置 → 外观 → 界面语言** 选择 **English**，重启应用后生效。图片标签的翻译词表可在 **设置 → 路径** 中单独配置。

## 模型库与本地图库

| 想做什么 | 从哪里开始 |
| --- | --- |
| 整理模型 | 扫描 `.safetensors`、`.ckpt` 和 `.pt`，按收藏夹、作者、底模或标签筛选。可给模型打分、写备注、添加私有标签和自定义触发词。这些个人记录独立于 Civitai 元数据保存。 |
| 补齐资料或检查新版 | 在 **下载** 页检查版本、保留共存旧版或忽略更新；在**元信息扫描**中按需更新元数据和预览图，按 SHA256 查找重复模型；在**元数据健康检查**中定位缺失或异常的文件。Civitai 同步失败时，可尝试从 CivArchive 补充元数据。 |
| 找回某张返图 | 图库从图片内嵌的生成信息匹配 LoRA 和 Checkpoint，支持 A1111 参数及常见 ComfyUI 工作流。可以组合多个标签、查看负面标签，或滚到标签流底部继续浏览。双击图片进入大图窗口，可切图、缩放，同时继续操作主界面。 |
| 比较两次生成 | 在 **工具箱 → 提示词解析 → 图片对比** 拖入两张图片，查看共同标签、各自独有的标签，以及种子、采样器、模型等参数的差异。ComfyUI 图片还可从图库打开工作流查看器，沿节点和连线检查生成过程。 |

![模型详情中的预览图、触发词和用户备注](readme/model.jpg)
![本地返图及其 TagFlow 标签筛选](readme/image.jpg)

**模型图库为空时**，先确认图片所在目录已启用，并在提示词解析页打开一张原图，查看是否保留了生成参数。部分 ComfyUI 工作流只记录模型名称。若按摘要匹配，可在 **设置 → 扫描与解析** 开启「ComfyUI 无摘要时允许名称匹配模型」。该选项适用于 LoRA 和 Checkpoint。

## 提示词与训练数据

- **Tag 浏览**支持查询和编辑翻译词表，也能统计图库中使用过的正负标签。多个词表按设置中的顺序合并，靠上的词表优先。编辑合并结果后，改动保存到该行的来源词表。
- **提示词模板**可以保存正负提示词和占位符。从图片标签、常用 Tag Picker 或模型触发词中选词，拼出提示词后可直接复制，也可将当前组合作为收藏保存。
- **WD14 反推**可以为单张图片生成带置信度的标签，并从历史记录恢复结果。准备 LoRA 训练集时，使用**批量 WD14 打标**为每张图片生成同名 `.txt`，可设置触发词前缀、后缀及已有文本的处理方式。此功能需要在 WD14 设置中指定 Python 环境和包含 `model.onnx`、`selected_tags.csv` 的模型目录。Python 环境需安装 `onnxruntime`、`numpy` 和 `Pillow`。
- **大模型提示词助手**可连接 Ollama 或 LM Studio，将选中的模型触发词、参考图和图库偏好用于生成或改写提示词。先启动本地服务，再在工具箱的大模型设置中选择后端和模型。

![批量 WD14 打标与训练用文本预览](readme/wd14-batch.jpg)

## 分析、同步与启动器

- **模型分析**按本地返图统计模型使用次数和常用标签，按目录、类别查看磁盘占用，还能通过共现图谱查看哪些标签和模型经常一起出现。
- **图片同步**提供文件夹同步预览、单向复制或移动以及双向同步。手机图库同步配合 [Android 客户端](https://github.com/hanbinhsh/SD_Image_Synchronizer_PE/releases/latest) 使用。
- **启动器**可配置并启动本机的 A1111 WebUI 和 ComfyUI，也可从已有启动脚本导入参数。

## 数据与备份

应用在可执行文件旁的 `config/` 目录保存设置和个人数据，包括收藏夹（`collections.json`）、评分与备注（`model_user_notes.json`）、提示词模板与收藏（`prompt_templates.json`）。升级前可备份整个目录。模型元数据 JSON 和预览图保存在模型文件旁，备份模型时也请一并保留。

## 从源码构建

Windows 开发环境可使用 **Qt 6.12.1 的 MSVC 64 位套件**、CMake 和 OpenSSL 开发库。安装 Qt 时包含 Widgets、Network、Concurrent、LinguistTools 及所需的图像格式插件（例如 WebP）。

1. 克隆或下载本仓库，在 Qt Creator 中打开 [CMakeLists.txt](CMakeLists.txt)。
2. 选择 MSVC 64 位套件和 Release 配置。如果 CMake 找不到 OpenSSL，将 `OPENSSL_ROOT_DIR` 指向对应的 64 位安装目录。
3. 构建并运行 `SD_LoRA_Manager`。有关界面翻译的更新方式，见[本地化说明](docs/localization.md)。

在 **关于 → 更新详情** 可以打开各版本的发布说明。欢迎通过 [Issues](https://github.com/hanbinhsh/SD-LoRA-Manager/issues) 反馈问题或建议。项目由 IceRinne 开发，采用 [MIT 许可证](LICENSE)。
