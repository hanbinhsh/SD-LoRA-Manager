# SD LoRA Manager

[简体中文](README.md) · **English**

SD LoRA Manager is a Windows desktop app for organizing Stable Diffusion models and finding the images you made with them. Pick a LoRA or checkpoint to see its trigger words, previews, and your own notes. Open its gallery to recover the prompt and settings behind a particular image. You can browse your collection while WebUI and ComfyUI are closed.

<!-- Screenshot slot: replace readme/cover.jpg and uncomment the next line. -->
<!-- ![Model library with cover art, author and tag filters](readme/cover.jpg) -->

## Getting started

1. Download the Windows build from [GitHub Releases](https://github.com/hanbinhsh/SD-LoRA-Manager/releases). Put it in a writable folder and run the app.
2. To use English on first launch, open **设置 → 外观 → 界面语言** (Settings → Appearance → Interface language), select **English**, and restart. Tag translation dictionaries are configured separately under **Settings → Paths**.
3. Under **Settings → Paths**, add your model folders and image output folders. For WebUI, typical choices are `models/Lora`, `models/Stable-diffusion`, and `outputs`. For ComfyUI, try `models/loras`, `models/checkpoints`, and `output`. If you organize files in subfolders by date or category, enable recursive scanning under **Settings → Scan & Parsing**.
4. Select a model in the library and open its **Gallery** to see matching local images. To search across models, open the full gallery and filter by tags.

## Models and images

| Task | Where to start |
| --- | --- |
| Organize a collection | Scan `.safetensors`, `.ckpt`, and `.pt` files. Filter by collection, author, base model, or tag. Ratings, notes, personal tags, and custom trigger words are stored separately from Civitai metadata. |
| Update models or fill in missing details | Open **Downloads** to check versions, keep an older version alongside a newer one, or ignore an update. **Metadata Scan** can refresh metadata and previews or find duplicate models by SHA256. **Metadata Health Check** identifies missing or invalid files. If Civitai lookup fails, you can try CivArchive for metadata. |
| Find an image made with a model | The gallery matches LoRAs and checkpoints using generation metadata embedded in images, including A1111 parameters and common ComfyUI workflows. Combine tag filters, include negative tags, or scroll to the end of the tag list to see more. Double-click an image to zoom or step through the gallery while keeping the main window usable. |
| Compare two generations | Open the prompt parsing tool and drop two images into **Image comparison** to see shared and unique tags alongside differences in seed, sampler, and model. For ComfyUI images, open the workflow viewer from the gallery to inspect nodes and their connections. |

<!-- ![Model details with previews, trigger words, and personal notes](readme/model.jpg) -->
<!-- ![Local image gallery with TagFlow filters](readme/image.jpg) -->

**If a model's gallery is empty**, check that its image folder is enabled, then open an original image in the prompt parser to see which generation parameters it contains. Some ComfyUI workflows record only model names. When matching by hash, enable **Allow ComfyUI name fallback when Hash is missing** under **Settings → Scan & Parsing** to match those images by LoRA or checkpoint name.

## Prompts and training captions

- **Tag Browser** lets you search and edit translation dictionaries and explore positive and negative tags used in your gallery. Enabled dictionaries are merged in the order shown in Settings, with the top entry taking priority. Edits in the merged view are saved to the dictionary that supplied the row.
- **Prompt Templates** stores positive and negative prompt templates with placeholders. Build a prompt from image tags, frequently used tags in the Tag Picker, or a model's trigger words. Copy the result or save the current combination as a favorite.
- **WD14 tagging** generates tags with confidence scores for a single image and lets you restore past results. To caption a LoRA training set, use the batch tagger to write a matching `.txt` beside each image. You can set a literal prefix or suffix and choose how to handle existing captions. In WD14 settings, select a Python environment with `onnxruntime`, `numpy`, and `Pillow`, and a model folder containing `model.onnx` and `selected_tags.csv`.
- **The LLM prompt assistant** connects to Ollama or LM Studio. Use model trigger words, reference images, and preferences drawn from your gallery to generate or revise a prompt. Start the local service, then select its backend and model in the LLM tool.

<!-- ![Batch WD14 tagging with a training caption preview](readme/wd14-batch.jpg) -->

## Analysis, sync, and launcher

- **Model Analysis** shows model use and frequent tags from local images, disk usage by folder and model type, and a co-occurrence graph for exploring which models and tags appear together.
- **Image Sync** previews folder sync operations and supports one-way copy, one-way move, and two-way sync. Mobile gallery sync works with the [Android companion app](https://github.com/hanbinhsh/SD_Image_Synchronizer_PE/releases/latest).
- **Launcher** starts local A1111 WebUI and ComfyUI installations with your chosen settings. It can also import arguments from an existing startup script.

## Data and backups

The `config/` folder beside the executable holds settings and personal data, including collections (`collections.json`), ratings and notes (`model_user_notes.json`), and prompt templates and favorites (`prompt_templates.json`). Back up this folder before upgrading. Model metadata JSON and preview images live beside the model files, so include them when backing up your models.

## Building from source

For Windows development, use the **Qt 6.12.1 MSVC 64-bit kit**, CMake, and the OpenSSL development libraries. Include Qt Widgets, Network, Concurrent, LinguistTools, and image format plugins for the formats you use (such as WebP).

1. Clone or download the repository and open [CMakeLists.txt](CMakeLists.txt) in Qt Creator.
2. Select the MSVC 64-bit kit and the Release configuration. If CMake cannot find OpenSSL, set `OPENSSL_ROOT_DIR` to your 64-bit OpenSSL installation.
3. Build and run `SD_LoRA_Manager`. To update the UI translations, see the [localization guide (Chinese)](docs/localization.md).

Open **About → Release notes** for the changes in each release. Bug reports and suggestions are welcome in [Issues](https://github.com/hanbinhsh/SD-LoRA-Manager/issues). Developed by IceRinne and released under the [MIT License](LICENSE).
