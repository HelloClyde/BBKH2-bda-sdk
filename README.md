# BBK H2 原生 BDA SDK

为步步高 @ibox H2 V3.20 编译可在桌面启动的原生 C 和 MIPS 汇编应用。支持 JZ4720 NAND 和 JZ4750L eMMC 两版固件。SDK 提供 GUI+ 窗口和控件、触摸与按键、RGB565 绘图、图像解码、系统文件选择器、FAT 文件访问、WAV 和 PCM 音频，以及帧计时和代码缓存接口。

## 快速开始

需要 Python 3.9 以上和 `mipsel-none-elf` GNU 工具链。在仓库目录运行以下 PowerShell 命令即可编译两个示例并生成 SDK 压缩包。Windows 设置脚本会校验 GCC 15.2.0 工具链压缩包的 SHA-256。

```powershell
python -m pip install -r requirements-build.txt
$h2Toolchain = ./scripts/setup-toolchain.ps1
python build_examples.py --toolchain "$h2Toolchain"
```

也可通过 `PATH`、`H2_TOOLCHAIN` 或 `--toolchain` 指定自己的工具链。构建结果在 `dist/`，包括 `H2_Hello.bda`、`H2_Game.bda`、SDK ZIP 和 SHA-256 清单。

把 BDA 复制到 H2 的 `A:\应用\程序`，然后在应用列表打开。游戏示例的可选贴图和音效放在 SD 卡的 `程序` 文件夹，文件名保持为 `H2DEMO.PNG` 和 `H2CLICK.WAV`。游戏示例可用方向键和触摸控制。

## 编译自己的应用

编写一个实现 `int h2_main(void)` 的 C 或汇编应用。带名称图标通过 `--icon-art` 生成，`--title` 会绘在普通和选中两帧的底部。此模式的名称限 8 个 GBK 字节，中文可用 `--icon-font` 指定含有相应字形的字体。

```powershell
python h2_bda.py examples/game.c --toolchain "$h2Toolchain" --title "H2游戏" --icon-art examples/H2DEMO.PNG -o dist/H2_Game.bda
```

## Codex 开发技能

[bbkh2-bda-dev](skills/bbkh2-bda-dev/SKILL.md) 介绍 H1 移植、首次刷新死机、系统选文件、GBK 点阵，以及从原厂窗口进入独立帧循环后触摸失效的排查方法。

可以直接让 Codex 阅读本仓库的 `skills/bbkh2-bda-dev/SKILL.md`。若要跨项目使用，将整个 `skills/bbkh2-bda-dev` 文件夹复制到 `$CODEX_HOME/skills/`（默认是用户主目录下的 `.codex/skills/`），新会话中输入 `$bbkh2-bda-dev 检查我的 H2 应用选完文件后为什么无法触摸`。技能可单独复制，编译时仍需项目使用的 SDK。

## 参考

- [接口、原厂服务表和图标参数](docs/api.md)
- [两版固件的验证范围](docs/validation.md)
- [源码许可证](LICENSE) · [来源与署名](NOTICE)
