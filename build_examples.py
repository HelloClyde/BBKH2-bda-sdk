"""Compile and package the H2 SDK examples from this checkout."""

import argparse
import hashlib
import io
import os
from pathlib import Path
import struct
import zipfile

from h2_bda import (BDA_CATEGORY, HEADER_SIZE, ICON_HEADER, ICON_SIZE, SDK, build,
                    default_icon, named_icons, pack_native, write_output)


EXAMPLES = (
    ("H2_Hello.bda", "H2 Demo", ("hello.c", "device.c"), "GUI and SD demo", None),
    ("H2_Game.bda", "H2 Game", ("game.c",), "Touch, direction keys and sound", "H2DEMO.PNG"),
)
SDK_ARCHIVE = "H2_V3.20_BDA_SDK.zip"


def verify_bda(blob, title, icons):
    header = bytearray(blob[:HEADER_SIZE])
    for index, tag in enumerate(b"DWRD" * 11):
        header[index] ^= tag
    marker, platform, version, category, file_size, entry, icon_offset, normal, selected = (
        struct.unpack_from("<9I", header)
    )
    checksum, = struct.unpack_from("<I", header, 0x84)
    if (marker, platform, version, category) != (0x004B4242, 0x5D245562, 0x01000102, BDA_CATEGORY):
        raise ValueError(f"{title} has an invalid BDA signature")
    if (icon_offset, normal, selected) != (HEADER_SIZE, ICON_SIZE, ICON_SIZE):
        raise ValueError(f"{title} has an invalid icon layout")
    if (file_size != len(blob) - 4 or entry != icon_offset + normal + selected
            or len(blob) - entry < 4 or (len(blob) - entry) % 4):
        raise ValueError(f"{title} has an invalid BDA size")
    title_bytes = title.encode("gbk")
    if (len(title_bytes) > 8 or header[0x2C:0x3C].split(b"\0", 1)[0] != title_bytes
            or checksum != sum(header[:0x84]) ^ 0x322D464B):
        raise ValueError(f"{title} has invalid metadata")
    if any(not icon.startswith(ICON_HEADER) for icon in icons) or blob[icon_offset:entry] != b"".join(icons):
        raise ValueError(f"{title} has invalid icon frames")


def make_archive(compiled):
    files = {
        Path("LICENSE"), Path("NOTICE"), Path("README.md"), Path("requirements-build.txt"),
        Path("__init__.py"), Path("h2_bda.py"), Path("build_examples.py"), Path("firmware-abi.csv"),
        Path("scripts/setup-toolchain.ps1"), Path("docs/api.md"), Path("docs/validation.md"),
        Path("skills/bbkh2-bda-dev/SKILL.md"), Path("skills/bbkh2-bda-dev/agents/openai.yaml"),
        Path("examples/hello.c"), Path("examples/device.c"), Path("examples/game.c"),
        Path("examples/H2DEMO.PNG"), Path("examples/H2DEMO.BMP"), Path("examples/H2CLICK.WAV"),
    }
    files.update(path.relative_to(SDK) for pattern in ("include/*.h", "src/*.c", "src/*.ld")
                 for path in SDK.glob(pattern))
    members = {name.as_posix(): (SDK / name).read_bytes() for name in files}
    members.update({f"examples/{name}": data for name, data in compiled.items()})
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(members.items()):
            entry = zipfile.ZipInfo(f"H2-BDA-SDK/{name}", (2026, 12, 12, 0, 0, 0))
            archive.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() is not None or len(archive.infolist()) != len(members):
            raise ValueError("The SDK archive failed verification")
    return output.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--toolchain", type=Path, default=os.environ.get("H2_TOOLCHAIN") or None)
    parser.add_argument("--icon-font", type=Path, help="Font used for the game example's title")
    parser.add_argument("--output", type=Path, default=SDK / "dist")
    args = parser.parse_args()
    compiled = {}
    for name, title, source_files, description, artwork in EXAMPLES:
        icons = (named_icons(SDK / "examples" / artwork, title, font_path=args.icon_font) if artwork else
                 (default_icon(False), default_icon(True)))
        payload, _ = build([SDK / "examples" / source for source in source_files], args.toolchain, [])
        blob = pack_native(payload, title=title, description=description, icons=icons)
        verify_bda(blob, title, icons)
        compiled[name] = blob
    artifacts = {**compiled, SDK_ARCHIVE: make_archive(compiled)}
    checksums = []
    for name, data in artifacts.items():
        digest = hashlib.sha256(data).hexdigest()
        checksums.append(f"{digest}  {name}\n")
        write_output(args.output / name, data)
        print(f"{name} ({len(data)} bytes) SHA-256 {digest}")
    write_output(args.output / "SHA256SUMS.txt", "".join(checksums).encode("ascii"))


if __name__ == "__main__":
    main()
