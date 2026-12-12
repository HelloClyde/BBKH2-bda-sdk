# H2 SDK 接口参考

构建和安装见 [快速开始](../README.md)。

## GUI 函数表与 H1

H2 也用 `GUI + 偏移` 调用原生 GUI 函数，窗口过程接收窗口句柄、消息和两个消息参数。比如 `h2_message_box(0, "你好，H2", "示例", H2_MB_OK)` 从 H2 的 GUI 表调用消息框。H1 源码迁移时需要按 H2 的 BDA 格式和服务表重新编译。[H1 SDK 消息框定义](https://github.com/MrDefinition1999/bbk-h1-bda-sdk/blob/main/sdk/include/h1_dialogs.h)

| 项目 | H2 V3.20 | H1 Y100 |
| --- | --- | --- |
| 普通应用入口 | `0x81C30040` | `0x83C00020` |
| GUI 表指针的位置 | `0x81C30004` | `0x83C00004` |
| 消息框槽位 | `GUI + 0x2AC` | `GUI + 0x2B8` |

两版 H2 V3.20 的 GUI、文件、堆和内核表指针分别位于 `0x81C30000` 的 `+0x04`、`+0x08`、`+0x10`、`+0x18`。SDK 使用 MIPS32 小端、o32、软浮点调用约定。运行时每次启动都清零 `.bss`，由加载器复制 `.data` 和代码。固件入口调用前已建立应用栈。[H2 固件与 BDA 格式分析](https://zhiyb.github.io/blog/2026/05/23/Reverse-engineering-BBK-ibox-H2/#bda-file-format)

## 系统文件选择器

从应用主线程调用，系统接管文件列表、触摸与按键。路径和标题使用 GBK 字节，目录以反斜杠结尾，支持 B 盘和 C 盘。扩展名不加点，以英文分号分隔。调用期间保留输入字符串，输出缓冲区单独提供。

~~~c
char path[520];
int selected = h2_select_file("B:\\GBA\\", "gba;gb;gbc", "选择游戏", path, sizeof path);
if (selected == 1)
    h2_message_box(0, path, "已选择", H2_MB_OK);
~~~

返回 1 时输出完整路径。取消返回 0，参数、接口或结果异常及缓冲区不足返回 -1，此时输出为空。接口参照 H2 V3.20「电子图书」和「电子画板」的原生流程，调用 GUI 表的 0x674 打开选择器，0x66C 获取选中项，0x670 释放结果链表。应用无需释放路径。

## 应用内存

V3.20 的 LCD 刷新目标占用高端内存。链接时确保代码、数据、清零区和自建栈的结束地址不超过 0x81F7A000。选用自定义链接脚本时也需保留此限制。

## 公共 API

以 [`include/h2_sdk.h`](../include/h2_sdk.h) 中的类型和签名为准。`include/h2_string.h` 提供 freestanding 构建用的 `memcpy`、`memset`、`memmove`、`memcmp` 和 `strlen` 声明。

| 用途 | 接口与约定 |
| --- | --- |
| 对话框和控件 | `h2_gui()->dialog_box` 接收 `H2Dialog`、父窗口、窗口过程和初始化参数。模板在调用期间保持有效。用 `get_dialog_item` 取得子控件，用 `send_message` 更新文字和列表。用 `end_dialog` 结束模态循环，余下消息交给 `default_dialog_proc`。 |
| 主窗口 | `create_main_window` 接收 `H2MainWindow`，`create_control` 可动态添加子控件。`move_window` 调整位置和尺寸，可用 `set_focus` 转移键盘焦点。`create_dialog_window` 建立非模态对话框。 |
| 菜单 | `create_menu` 建立菜单栏，`create_popup_menu` 建立弹出菜单。`insert_menu_item` 插入 `H2MenuItem`，`GetMenu` 对应 `get_menu`。`H2_MENU_BY_POSITION` 按从零开始的位置选择菜单项。 |
| 消息循环 | `post_message` 和 `send_notify_message` 将消息放入队列。`get_message` 取消息，`translate_message` 转换键盘消息，`dispatch_message` 调用目标窗口过程。`post_quit_message` 结束对应窗口的消息循环。 |
| 消息和输入 | `H2_MSG_INITDIALOG` 用于创建后的初始化，`H2_MSG_COMMAND` 的 `wparam` 低 16 位为控件 ID，可用 `h2_command_id` 提取。键盘消息的 `wparam` 为扫描码。`h2_run_fullscreen` 建立无边框模态窗口，固件继续分发消息。`h2_decode_touch` 读取窗口客户区的触摸坐标与原始标志。 |
| GUI 消息循环内的按住状态 | `h2_key_down` 查询一个扫描码，`h2_read_keys` 把原厂键盘状态复制到 `H2Keys.down`。`h2_read_pointer` 读取原厂输入驱动当前的屏幕坐标和按钮位，笔尖按下时 `buttons & H2_POINTER_PRESSED` 有值。 |
| 独立游戏循环 | 不运行 GUI 消息循环时使用非阻塞的 h2_poll_pointer 和 h2_poll_keys。前者从触屏中断状态和系统校准函数取得屏幕坐标，按下和移动阶段都有 H2_POINTER_PRESSED 标志。坐标仅在按住时有效。需要判断抬笔位置时，调用方应保存最后一次按住的坐标。后者以原厂实体键读数更新左右、跳出和确定键。 |
| 返回系统界面 | 独立循环结束后，进入文件选择器或退出前调用一次 h2_finish_polling()。该操作丢弃积压的共享输入队列消息，不能每帧调用，也不要在 GUI 消息循环中调用。 |
| 时间 | `set_timer(window, id, interval_ms)` 注册窗口定时器，用 `H2_MSG_TIMER` 的 `wparam` 识别 `id`。`reset_timer` 重设周期，`is_timer_installed` 查询，`kill_timer` 注销。`get_tick_count` 按 10 毫秒步进，`h2_read_clock` 读取设备日历时间。 |
| 文件与目录 | `H2Files` 提供文件读写、`clear_error`、`flush`、目录枚举、`change_directory`、`get_cwd` 和卷同步。`get_disk_space` 查询 A、B 或 SD 的簇数和扇区大小。`h2_file_stat` 查询文件大小和路径类型。`read/write` 返回完成的元素数，`seek` 返回新位置。 |
| 资源文件 | `h2_blob_load` 将整个文件读入 `H2Blob`，用 `h2_blob_free` 释放。空文件成功加载时 `size` 为 `0`。 |
| 堆内存 | `h2_malloc`、`h2_calloc`、`h2_realloc`、`h2_free` 调用固件分配器。分配失败时返回 `NULL`。 |
| Framebuffer | `h2_framebuffer()` 返回可读写的 `uint16_t *`，像素为 RGB565。`h2_read_rgb565` 和 `h2_blit_rgb565` 读写完全位于屏幕内的矩形。`h2_present_region` 或 `h2_present_full` 把绘图结果交给原厂 LCD 驱动。 |
| 原厂画布 | `get_client_dc`、`get_window_dc` 和 `release_dc` 操作窗口绘图上下文。`create_compatible_dc` 和 `delete_compatible_dc` 管理离屏画布。原厂绘图支持像素、线段、折线、矩形、圆、填充和裁剪，也可以在 DC 之间复制或缩放。 |
| 图像 | `h2_image_load` 读文件，`h2_image_decode` 读内存。按文件内容识别 BMP、JPEG 和 PNG，输出紧密排列的 RGB565 像素。RGBA PNG 另输出每像素 8 位透明度，两者均由 `h2_image_free` 释放。 |
| 系统字体 | `h2_text_measure` 和 `h2_text_draw` 使用原厂 GBK 字体。原生 DC 可查询和选择字体，读写背景模式、制表位和文字行距。 |
| 音频 | `h2_audio_open_file` 打开文件，`h2_audio_open_wav` 加载内存 WAV。`h2_audio_play_times` 和 `h2_audio_play_range` 支持重复次数与播放区间。`h2_audio_pause`、`h2_audio_resume` 和 `h2_audio_seek` 操作当前播放的声音。`h2_audio_get_info` 查询时长、进度、格式和播放状态。 |

### 自定义窗口循环

调用 `create_main_window` 时填写标题、窗口过程和屏幕坐标。窗口外边界与 `rectangle` 的右、下端点均计入范围。主窗口关闭时先发出 `post_quit_message`，退出消息循环后调用 `destroy_main_window`、`discard_messages` 和 `release_main_window`。用 `create_dialog_window` 创建的窗口由 `destroy_dialog_window` 清理。

```c
const H2Gui *gui = h2_gui();
H2Message message;
while (gui->get_message(&message, window) > 0) {
    gui->translate_message(&message);
    gui->dispatch_message(&message);
}
gui->destroy_main_window(window);
gui->discard_messages(window);
gui->release_main_window(window);
```

处理重绘消息时，先用 `begin_paint(window)` 获取带无效区裁剪的客户区 DC，绘制后调用 `end_paint(window, dc)`。`select_clip_rect` 使用半开矩形，传 `NULL` 恢复默认裁剪。拖动时可用 `set_capture(window)` 捕获指针，收到抬起消息后调用 `release_capture()`。

添加文字菜单项时，将 `H2MenuItem` 清零，设置 `type = H2_MENU_STRING`，给 `type_data` 传入转成 `uintptr_t` 的 GBK 字符串指针。`remove_menu_item` 保留该项的子菜单，`delete_menu_item` 一并释放子菜单。将菜单用 `set_menu` 装到主窗口后，窗口释放流程会清理所挂菜单。

`bit_blt` 和 `stretch_blt` 的源 DC 与坐标在前，目标 DC 与坐标在后，复制模式使用 `H2_BLIT_COPY`。需要在绘图前把逻辑坐标缩放到设备坐标时，可在离屏或窗口 DC 上设置 `H2_MAP_ANISOTROPIC` 以及窗口和视口的原点与范围。范围的两个分量都须非零。

## 游戏开发

用 `h2_run_fullscreen(游戏窗口过程, 参数)` 进入原厂消息循环，在窗口过程中处理 `H2_MSG_INITDIALOG` 做初始化，收到 `H2_MSG_PAINT` 时重画。需要周期更新时，调用 `h2_gui()->set_timer` 并处理 `H2_MSG_TIMER`。调用 `end_dialog` 退出。

- **触摸。** `h2_decode_touch` 对触摸消息返回 `1`。`H2Touch` 保留按下、抬起、双击和移动的消息号，`x`、`y` 来自 `lparam` 的低、高 16 位有符号坐标。全屏窗口的原点是 `(0, 0)`。原厂消息中 `flags & H2_TOUCH_PRESSED` 表示笔尖按下，可配合按下和抬起跟踪拖动。
- **键盘。** `H2_MSG_KEYDOWN` 和 `H2_MSG_KEYUP` 适合触发一次性动作。在 `H2_MSG_TIMER` 调用 `h2_read_keys` 读取按住状态，返回 `0` 表示复制成功。示例每 30 毫秒更新方向，同一帧读取水平和垂直键。
- **直接绘图。** 绘图缓冲区为 480 × 272，每行 `H2_FRAMEBUFFER_STRIDE` 个像素，也就是 `H2_FRAMEBUFFER_PITCH` 字节。像素索引为 `y * H2_FRAMEBUFFER_STRIDE + x`。应用在自己的窗口前台绘图，修改结束后提交全屏或发生变化的矩形。矩形用左上角坐标加宽高表示。
- **贴图。** JPEG 支持 8 位基线及渐进式的彩色和灰度图片，最多 1,536,000 像素。PNG 支持每通道 8 位的非隔行 RGB 和 RGBA。BMP 支持 24 位 RGB、16 位 RGB555 和带 RGB565 位掩码的 16 位图片，允许两种行序。`h2_image_load_bmp` 可逐行读入 BMP 文件。
- **透明与缩放。** 把 `H2Image` 初始化为 `{0}`，加载成功返回 `0`，用完调用 `h2_image_free`。`h2_blit_sprite` 的源行距以像素计。`h2_blit_sprite_scaled` 按目标宽高最近邻缩放和裁剪，可直接按 `H2Image.alpha` 混合。传 `H2_OPAQUE` 关闭色键，传 RGB565 颜色值可额外跳过该颜色。
- **文字。** 可把原厂系统字体用于菜单、按钮、分数和状态文字。使用 UTF-8 编写 C 字符串，由构建器转成 GBK。`h2_text_draw` 将字形写入绘图缓冲区，和其他绘制一起提交刷新。
- **音效。** 打开失败返回 `NULL`。播放和停止返回 `1` 表示播放器接受请求。`h2_audio_play_times(audio, 2)` 总共播放两次，传 `0` 循环至停止。查询成功返回 `1`，`H2AudioInfo` 以毫秒报告时长和进度，采样率用 Hz，比特率用 bit/s。退出前停止并关闭音频，内存 WAV 数据须保留到关闭句柄后。随包的点击音为 16 kHz、16 位单声道 PCM WAV。
- **读写。** A、B、C 盘分别使用 `A:\`、`B:\`、`C:\`，C 盘对应 SD 卡。`h2_file_read_exact` 和 `h2_file_write_exact` 按指定字节数传输，成功返回 `0`，短读、短写或错误返回 `-1`。`h2_file_size` 返回字节数，成功时保留原文件位置。写入后检查 `close` 的返回值，需要把卷的待写数据提交给介质时调用 `sync(H2_DRIVE_A)`、`sync(H2_DRIVE_B)` 或 `sync(H2_DRIVE_SD)`。

### 运行游戏示例

使用 SD 应用安装器时，把 `dist/H2_Game.bda` 放到 SD 卡根目录的 `程序` 文件夹，并选中该 BDA 安装。可选资源 `examples/H2DEMO.PNG` 和 `examples/H2CLICK.WAV` 也放在该文件夹。贴图加载依次尝试 PNG 和旧版 `H2DEMO.BMP`，缺少贴图时绘制方块，音效在 WAV 存在时启用。

从应用列表启动「H2 游戏示例」。触摸拖动或按方向键可移动精灵，左下「存档」保存位置并播放音效，空格试听音效，右下「退出」或 Esc 退出。示例轮流写入 `B:\H2SDK0.SAV` 和 `B:\H2SDK1.SAV`，启动时恢复最新的有效记录。

## GBA 等模拟器的底层接口

**实时 PCM。** `h2_pcm_open(32000, 2)` 打开 32 kHz、双声道、交错排列的有符号 16 位 PCM。声道数可设为 `1` 或 `2`。两版共用的采样率有 8000、11025、12000、16000、22050、24000、32000、44100 和 48000 Hz。以 32768 Hz 输出的核心可在平台层重采样到 32000 Hz。

`h2_pcm_write` 接收帧数并返回已复制的帧数，每次最多提交一个原厂缓冲区。提交量以 16 字节为单位，双声道每组 4 帧，单声道每组 8 帧。队列写满时返回 `0`，应用保留剩余帧以便下一轮继续提交。`h2_pcm_get_status` 查询 DMA 播放位置、已写和待播帧数及缓冲是否可写。`h2_pcm_discard` 在切换游戏或读档时清空排队音频并重置计数。WAV 播放器与 PCM 共用声卡，切换到 PCM 前先停止 WAV，离开播放界面时调用 `h2_pcm_close`。

**帧计时。** `h2_frame_clock_start` 借用空闲 TCU5，将 RTC 时钟四分频。`h2_frame_clock_read` 写出从启动开始累计的 64 位计数，频率为 `H2_FRAME_CLOCK_HZ`，每刻约 122 微秒。RTC 秒计数用于跨越 16 位计数器回绕。计时器不可用时，`start` 返回 `-1`，可回退到 `get_tick_count`。退出前调用 `h2_frame_clock_stop` 归还通道并还原原有状态。[Ingenic TCU5 初始化顺序](https://storage.googleapis.com/google-code-archive-downloads/v2/code.google.com/dingoo-sdk/JZ4740_pm.pdf#page=183)

**JIT 代码缓存。** 将 `H2CodeBuffer` 初始化为 `{0}`，用 `h2_code_alloc(&buffer, bytes)` 申请 32 字节对齐的缓存 RAM。成功后向 `buffer.data` 写入 MIPS 指令。每次生成或改写指令后，先调用 `h2_code_sync(&buffer, offset, bytes)`，再执行对应代码。同步先回写 D-cache，再失效 I-cache。用完调用 `h2_code_free`。分配量取决于当前可用的连续固件堆空间。

## 原厂服务表索引

[`firmware-abi.csv`](../firmware-abi.csv) 记录两版各 1,198 个入口的服务区偏移、表内偏移和目标地址。`sdk_binding` 标明 SDK 已提供的 C 入口。`reference_9288t_name` 通过与 9288T 开发包中同序的表段对照得到，可用于定位还在分析的 H2 函数。H2 的参数、结构体和调用条件以本机固件为准。[9288T 开发包](https://gitee.com/BBK_9288T/app_env)

| `H2Service` | 服务区偏移 | 表内代码入口 |
| --- | --- | ---: |
| `H2_SERVICE_GUI` | `+0x04` | 724 |
| `H2_SERVICE_FILES` | `+0x08` | 35 |
| `H2_SERVICE_MEDIA` | `+0x0C` | 107 |
| `H2_SERVICE_HEAP` | `+0x10` | 12 |
| `H2_SERVICE_KERNEL` | `+0x18` | 265 |
| `H2_SERVICE_DISPLAY` | `+0x28` | 19 |
| `H2_SERVICE_INPUT` | `+0x2C` | 15 |
| `H2_SERVICE_OS2` | `+0x34` | 21 |

表指针由固件写入 `0x81C30000` 服务区。`h2_service_entry(table, byte_offset)` 查询当前设备的入口地址，偏移须按 4 字节对齐，越界时返回 `0`。显示表前四个数据字段占 `+0x00` 至 `+0x0C`，函数从 `+0x10` 开始。直接调用入口时，函数指针使用已经核实的 MIPS o32 签名。

JPEG 内存解码使用 GUI 表的 `+0xA40`。PNG 使用 OS2 的原厂解码入口，V3.20 NAND 为 `0x80493E10`，eMMC 为 `0x80482DE0`。SDK 根据固件版本选取地址，核对入口指令后调用，再将原厂行缓冲转换为 `H2Image`。

## 验证

工作区的 `verify_sdk.py` 在原厂 V3.20 NAND 和 eMMC 上做指令级模拟。验证覆盖服务地址查询、BDA 加载、窗口和控件、消息与输入、离屏绘图、图像解码、FAT、日历和堆分配器。GBA 平台的验证运行原厂 PCM 队列和 DMA 完成处理器，并用硬件模型推进播放位置与 TCU 计数。JIT 验证检查缓存指令顺序，并执行生成和改写后的 MIPS 代码。真机音频、计时和帧率仍待实测。

在 H2 工作区根目录执行。验证需要 `pyelftools`、`unicorn`、`pyfatfs`、`Pillow` 以及原厂 H2 V3.20 一卡恢复 ZIP。

```powershell
python -B -X utf8 verify_sdk.py --firmware 'D:/Downloads/视频学习机_H2_V3.20_一卡系统恢复.zip'
python -B -X utf8 audit_abi.py --firmware 'D:/Downloads/视频学习机_H2_V3.20_一卡系统恢复.zip'
```

生成带参考名称的索引时，为 `audit_abi.py` 增加 `--reference-tables`，参数为 9288T 开发包的 `include/RT_table` 目录。
