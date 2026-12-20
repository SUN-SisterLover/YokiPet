<p align="center">
  <img src="docs/images/wheel.png" width="218" alt="薄荷水滴桌宠与十瓣工具轮盘">
</p>

<h1 align="center">YokiPet</h1>

<p align="center">给画师用的 PNG 桌宠。右键打开轮盘，排稿、计时、找参考、取色。</p>

<p align="center">
  <a href="https://github.com/SUN-SisterLover/YokiPet/releases/latest/download/YokiPet.exe"><strong>下载 Windows x64 版</strong></a>
  · <a href="docs/GUIDE.md">使用手册</a>
  · <a href="CHANGELOG.md">更新日志</a>
  · <a href="https://github.com/SUN-SisterLover/YokiPet/releases">所有版本</a>
</p>

## 开始使用

下载 `YokiPet.exe`，放在自己有写入权限的文件夹里，双击启动。公开版自带薄荷水滴，可以在「设置 → 模型管理」导入自己的透明 PNG。

- **打开工具**　右键单击角色，再点花瓣。也可以按住右键，划到对应花瓣松开。
- **调整大小**　在「显示设置」里改「整体大小」。只调整角色与轮盘的相对位置和大小，用「位置微调」。
- **升级旧版**　在「设置 → 通用设置 → 软件更新」点「检查更新」。重启前请留好临时参考图，保存想保留的临时色卡。

**[v0.1.7 更新了什么？](CHANGELOG.md)**　这次加入了调色板、屏幕取色、待排期订单池和桌面搜索栏。订单可以单独记工时，画画时也能用快捷键控制参考图。

## 从接稿到交稿

接到委托还没定日期时，只填单名就能存进「待排期」。确定档期后把卡片拖进日历，点订单上的播放键开始计时。关掉日历，桌宠上仍能看见本次时长。

<p align="center">
  <img src="docs/images/orders.png" width="760" alt="排单月历，顶部是当前订单的计时条，底部是待排期订单池">
</p>

每单可以附三张参考图。「事件」里能查看临近开工、交稿和逾期的订单，也能添加单独的定时提醒。[了解订单、计时与提醒](docs/GUIDE.md#排单与计时)

## 找参考，放到画布旁

| 网页搜索 | 快速参考 |
| :--- | :--- |
| ![搜索栏展开常用参考站点，已选中 pixiv](docs/images/search.png) | ![快速参考窗口中的示例插画与浮动工具栏](docs/images/reference.png) |
| 点「＋」选站点，用同一组关键词依次搜索。默认搜索打开综合网页，搜完保留输入。 | 拖入图片或框选截图。窗口可以分别置顶、调透明度和开启穿透，图片可以翻转、缩放、旋转和撤回。 |

在 Windows 上，默认按 `Ctrl+Alt+F9` 切换全局快捷键。开启后，已绑定的按键优先控制桌宠。调好参考图后，再按一次就能把按键交回绘画软件。

[搜索与收藏](docs/GUIDE.md#网页搜索) · [参考窗口与快捷键](docs/GUIDE.md#快速参考)

## 从屏幕取一笔颜色

用「屏幕取色」选中像素，就会复制六位 HEX 色码。打开「调色板」，可以继续调明度、找冷暖变化，或把整张图提炼成自己的色卡。

| 色轮 | 藏色 | 图片提色 |
| :---: | :---: | :---: |
| ![色轮和 HSB 滑条](docs/images/palette.png) | ![深色主题下的藏色面板](docs/images/tones.png) | ![从一张插画生成临时色卡](docs/images/extract.png) |

在小画板上试色，轻点笔迹就能取回颜色。Windows 版还可以与 Photoshop、CLIP STUDIO PAINT 双向同步绘画色。CSP 首次连接需要框选配对二维码。

[取色与调色](docs/GUIDE.md#调色板) · [连接绘画软件](docs/GUIDE.md#颜色同步)

## 数据与备份

在 Windows 上按 `Win+R`，输入 `%APPDATA%\YokiPet\YokiPet` 打开数据目录。换电脑时，先退出桌宠，再复制整个目录，排单图片、色卡和自定义角色也会一起带走。[各平台路径与更新问题](docs/GUIDE.md#数据与更新)

<details>
<summary><strong>从源码构建</strong></summary>

项目使用 C11、SDL3 和桌面 OpenGL。需要 CMake 3.24 或更高版本、C11 编译器和 OpenGL 开发文件。默认首次配置会联网获取 SDL3、yyjson、stb、Nuklear 和 miniaudio，Windows 还会获取用于识别配对二维码的 quirc。

### Windows x64

在安装了 Visual Studio 2022「使用 C++ 的桌面开发」组件的环境中运行 `build.bat`，也可以手动构建。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DYOKIPET_FETCH_DEPS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

双击 `build/Release/YokiPet.exe` 启动。发布 Windows 更新时，先递增 `CMakeLists.txt` 中的版本号，再将同一次构建生成的 `YokiPet.exe` 和 `update.json` 上传到对应的 GitHub 正式版，标签格式为 `vX.Y.Z`。客户端读取 Latest 版本的清单。

### Linux 与 macOS

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DYOKIPET_FETCH_DEPS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

部分功能依赖 Windows 系统接口，详见[使用手册](docs/GUIDE.md)。

### 内置资源

默认角色位于 `resources/assets/models/standard/pet.png`。设置侧栏、Windows 图标和点按声音分别使用 `resources/assets/logo.png`、`resources/assets/windows-icon.png` 和 `resources/assets/press.wav`。需要重建公开素材时，安装 Pillow 后运行 `python scripts/generate-public-assets.py`。

</details>

## 许可

源代码采用 [AGPL-3.0-only](LICENSE)。第三方组件的许可见[第三方声明](THIRD_PARTY_NOTICES.md)和[随程序分发的许可文件](resources/assets/licenses)。
