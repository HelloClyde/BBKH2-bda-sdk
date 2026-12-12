"""Build a standalone native BDA for the BBK H2 V3.20 desktop."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


SDK = Path(__file__).resolve().parent
TOOL_PREFIX = "mipsel-none-elf-"
ENTRY = 0x81C30040
HEADER_SIZE = 0x88
MAX_FILE_SIZE = 0x400000
ICON_WIDTH, ICON_HEIGHT = 72, 90
ICON_NAME_BYTES = 8
ICON_HEADER = struct.pack("<6H", ICON_WIDTH, ICON_HEIGHT, 24, 1, ICON_WIDTH, ICON_HEIGHT)
ICON_SIZE = len(ICON_HEADER) + ICON_WIDTH * ICON_HEIGHT * 3
BDA_CATEGORY = 0x46
BDA_DATE = b"2026-12-11 00:00:00"


def pack_native(payload, *, title, description, icons, category=BDA_CATEGORY):
    """Wrap a flat image with the H2 header and two RGB565 + alpha icons."""
    if len(payload) < 4 or len(payload) % 4:
        raise ValueError("The MIPS payload must contain complete 32-bit words")
    title = title.encode("gbk")
    if isinstance(description, str):
        description = description.encode("gbk")
    if not title or len(title) >= 0x10 or len(description) >= 0x34:
        raise ValueError("BDA title must be 1–15 GBK bytes and description at most 51 GBK bytes")
    if b"\0" in title or b"\0" in description:
        raise ValueError("BDA metadata may not contain NUL bytes")
    if len(icons) != 2 or any(len(icon) != ICON_SIZE or not icon.startswith(ICON_HEADER)
                              for icon in icons):
        raise ValueError("Expected two H2 72 × 90 RGB565 + alpha icons")

    start = HEADER_SIZE + 2 * ICON_SIZE
    total = start + len(payload)
    if ENTRY + len(payload) > 0x81F7A000:
        raise ValueError("The native payload overlaps the H2 LCD buffers")
    if total > MAX_FILE_SIZE:
        raise ValueError("The H2 loader accepts BDA files of at most 4 MiB")
    header = bytearray(HEADER_SIZE)
    struct.pack_into("<11I", header, 0, 0x004B4242, 0x5D245562, 0x01000102,
                     category, total - 4, start, HEADER_SIZE, ICON_SIZE, ICON_SIZE, 0, 0)
    header[0x2C:0x2C + len(title)] = title
    header[0x3C:0x4F] = BDA_DATE
    header[0x50:0x50 + len(description)] = description
    struct.pack_into("<I", header, 0x84, sum(header[:0x84]) ^ 0x322D464B)
    for i, byte in enumerate(b"DWRD" * 11):
        header[i] ^= byte
    return bytes(header) + b"".join(icons) + payload


def default_icon(selected):
    data = bytearray(ICON_HEADER)
    screen_color = 0x1D56 if selected else 0x1C71
    for y in range(ICON_HEIGHT):
        for x in range(ICON_WIDTH):
            color, alpha = 0, 0
            if 5 <= x < 67 and 21 <= y < 66:
                color, alpha = 0x18E4, 255
            if 9 <= x < 63 and 25 <= y < 62:
                color = screen_color
            if (15 <= x < 36 and 34 <= y < 37) or (15 <= x < 53 and 42 <= y < 45):
                color = 0xE71C
            if 15 <= x < 43 and 50 <= y < 53:
                color = 0xAFE0
            data.extend(struct.pack("<HB", color, alpha))
    return bytes(data)


def png_icon(path):
    try:
        from PIL import Image
    except ImportError as error:
        raise ValueError("Custom PNG icons require Pillow (python -m pip install Pillow)") from error

    with Image.open(path) as image:
        if image.format != "PNG" or image.size != (ICON_WIDTH, ICON_HEIGHT):
            raise ValueError(f"Expected a 72 × 90 PNG icon: {path}")
        return encode_icon(image)


def encode_icon(image):
    if image.size != (ICON_WIDTH, ICON_HEIGHT):
        raise ValueError("Expected a 72 × 90 image")
    pixels = image.convert("RGBA").tobytes()
    data = bytearray(ICON_HEADER)
    for red, green, blue, alpha in struct.iter_unpack("4B", pixels):
        color = ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
        data.extend(struct.pack("<HB", color, alpha))
    return bytes(data)


def _label_font(title, font_path, scale):
    from PIL import ImageFont

    windows_fonts = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
    candidates = (font_path,) if font_path is not None else (
        windows_fonts / "msyhbd.ttc",
        windows_fonts / "simhei.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/System/Library/Fonts/PingFang.ttc",
        windows_fonts / "arialbd.ttf",
        "DejaVuSans-Bold.ttf",
    )
    for candidate in candidates:
        try:
            font = ImageFont.truetype(str(candidate), 15 * scale)
        except OSError:
            continue
        missing = bytes(font.getmask("\u0378"))
        if any(bytes(font.getmask(char)) == missing for char in set(title) if not char.isspace()):
            continue
        for size in range(font.size, 7 * scale - 1, -1):
            if size != font.size:
                font = font.font_variant(size=size)
            left, top, right, bottom = font.getbbox(title)
            if right - left <= (ICON_WIDTH - 10) * scale and bottom - top <= 17 * scale:
                return font, (left, top, right, bottom)
    raise ValueError("Set --icon-font to a TrueType or OpenType font that can render the icon title")


def named_icons(artwork, title, *, font_path=None):
    """Make normal and selected H2 icons with artwork above a one-line title."""
    if not title.strip() or not title.isprintable() or len(title.encode("gbk")) > ICON_NAME_BYTES:
        raise ValueError("A named icon needs a printable title of 1–8 GBK bytes")
    try:
        from PIL import Image, ImageDraw, ImageEnhance, ImageOps
    except ImportError as error:
        raise ValueError("Named icons require Pillow (python -m pip install Pillow)") from error

    scale, label_top, label_height = 3, 68, 20
    width, height = ICON_WIDTH * scale, ICON_HEIGHT * scale
    font, (left, top, right, bottom) = _label_font(title, font_path, scale)
    text_width, text_height = right - left, bottom - top
    with Image.open(artwork) as source:
        image = source.convert("RGBA")
    bounds = image.getchannel("A").point(lambda alpha: 255 if alpha >= 12 else 0).getbbox()
    if bounds is None:
        raise ValueError("The icon artwork must contain a visible image")
    image = ImageOps.contain(image.crop(bounds), ((ICON_WIDTH - 8) * scale, (label_top - 5) * scale),
                             Image.Resampling.LANCZOS)
    selected = ImageEnhance.Brightness(image.convert("RGB")).enhance(1.18)
    selected.putalpha(image.getchannel("A"))

    frames = []
    for art, fill, outline in ((image, "#0f2239", "#496e95"), (selected, "#19446a", "#86d4ff")):
        frame = Image.new("RGBA", (width, height))
        frame.paste(art, ((width - art.width) // 2, (label_top * scale - art.height) // 2))
        draw = ImageDraw.Draw(frame)
        draw.rounded_rectangle((2 * scale, label_top * scale, width - 2 * scale - 1,
                                (label_top + label_height) * scale - 1),
                               radius=5 * scale, fill=fill, outline=outline, width=scale)
        draw.text(((width - text_width) // 2 - left,
                   label_top * scale + (label_height * scale - text_height) // 2 - top),
                  title, font=font, fill="#f4fbff")
        frames.append(encode_icon(frame.resize((ICON_WIDTH, ICON_HEIGHT), Image.Resampling.LANCZOS)))
    return tuple(frames)


def find_tools(directory):
    programs = {}
    for name in ("gcc", "objcopy"):
        program = TOOL_PREFIX + name
        if directory is not None:
            found = next((directory / filename for filename in (program, program + ".exe")
                          if (directory / filename).is_file()), None)
        else:
            found = shutil.which(program)
        if found is None:
            raise ValueError(f"Could not find {program}. Use --toolchain to specify its bin directory")
        programs[name] = Path(found).resolve()
    if programs["gcc"].parent != programs["objcopy"].parent:
        raise ValueError("Use --toolchain to select gcc and objcopy from the same toolchain")
    return programs


def run(program, *arguments):
    subprocess.run([str(program), *map(str, arguments)], check=True)


def write_output(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(data)
        temporary.replace(path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def build(sources, toolchain, includes):
    tools = find_tools(toolchain)
    architecture = ["-EL", "-mips32", "-mabi=32", "-msoft-float", "-G0",
                    "-mno-abicalls", "-fno-pic"]
    flags = [*architecture, "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
             "-ffunction-sections", "-fdata-sections", "-g", "-Os", "-Wall", "-Wextra"]
    with tempfile.TemporaryDirectory(prefix="h2-sdk-") as directory:
        scratch = Path(directory)
        objects = []
        sdk_sources = sorted((SDK / "src").glob("*.c"))
        for index, source in enumerate([*sdk_sources, *sources]):
            if source.suffix not in (".c", ".S", ".s") or not source.is_file():
                raise ValueError(f"Expected a C or assembly source file: {source}")
            obj = scratch / f"{index}.o"
            language_flags = ["-std=c11", "-finput-charset=UTF-8", "-fexec-charset=GBK"] if (
                source.suffix == ".c"
            ) else []
            include_flags = [flag for path in (SDK / "include", *includes) for flag in ("-I", path)]
            run(tools["gcc"], *flags, *language_flags, *include_flags, "-c", source, "-o", obj)
            objects.append(obj)

        elf = scratch / "app.elf"
        flat = scratch / "app.bin"
        run(tools["gcc"], *architecture, "-nostdlib", "-Wl,--gc-sections,--build-id=none",
            "-T", SDK / "src/h2.ld", *objects, "-lgcc", "-o", elf)
        image = elf.read_bytes()
        if image[:6] != b"\x7fELF\x01\x01" or struct.unpack_from("<HHI", image, 16) != (2, 8, 1):
            raise ValueError("Expected an ELF32 little-endian MIPS executable")
        if struct.unpack_from("<I", image, 24)[0] != ENTRY:
            raise ValueError("The entry point of the linked image must be 0x81C30040")
        run(tools["objcopy"], "-O", "binary", elf, flat)
        payload = flat.read_bytes()
        return payload + b"\0" * (-len(payload) % 4), image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", type=Path, nargs="+", help="C, .S or .s files")
    parser.add_argument("-o", "--output", required=True, type=Path)
    parser.add_argument("--title", required=True, help="Desktop title, up to 15 GBK bytes")
    parser.add_argument("--description", default="H2 V3.20")
    parser.add_argument("--toolchain", type=Path, default=os.environ.get("H2_TOOLCHAIN") or None,
                        help="Directory containing mipsel-none-elf-gcc and objcopy")
    parser.add_argument("-I", "--include", dest="includes", type=Path, action="append", default=[])
    icons = parser.add_mutually_exclusive_group()
    icons.add_argument("--icon", type=Path, help="Normal 72 × 90 RGBA PNG")
    icons.add_argument("--icon-art", type=Path, help="Artwork for two generated icons labeled with --title")
    parser.add_argument("--selected-icon", type=Path, help="Selected 72 × 90 RGBA PNG")
    parser.add_argument("--icon-font", type=Path, help="Font file for --icon-art")
    parser.add_argument("--elf", type=Path, help="Also save the linked ELF with symbols")
    args = parser.parse_args()

    try:
        if args.elf and args.elf.suffix.lower() != ".elf":
            raise ValueError("Choose a .elf filename for --elf")
        if args.output.suffix.lower() != ".bda":
            raise ValueError("Choose a .bda output filename")
        if args.icon_art:
            if args.selected_icon:
                raise ValueError("--icon-art already generates the selected icon")
            icon_frames = named_icons(args.icon_art, args.title, font_path=args.icon_font)
        else:
            if args.icon_font:
                raise ValueError("--icon-font requires --icon-art")
            normal_icon = png_icon(args.icon) if args.icon else default_icon(False)
            selected_icon = png_icon(args.selected_icon) if args.selected_icon else (
                normal_icon if args.icon else default_icon(True)
            )
            icon_frames = normal_icon, selected_icon
        payload, elf = build(args.sources, args.toolchain, args.includes)
        blob = pack_native(payload, title=args.title, description=args.description,
                           icons=icon_frames)
        if args.elf:
            write_output(args.elf, elf)
        write_output(args.output, blob)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{error}\n")
    print(f"{args.output} ({len(blob)} bytes) SHA-256 {hashlib.sha256(blob).hexdigest()}")


if __name__ == "__main__":
    main()
