"""Read-only inventory of shipped desktop packages and the Android APK."""

import argparse
from collections import defaultdict
import gzip
import json
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import zipfile


SDK_VARIANT = re.compile(
    r"^(aes128|disasm|fmt|libavcodec|libavutil|mspack|o1heap|rexgpu-xenos|rexruntime|"
    r"SDL3-static|SDL3_test|spdlog|TracyClient|xxhash)(d|rd)\.(dll|lib)$", re.I,
)


def component(path, paths=()):
    name = path.rsplit("/", 1)[-1]
    if name.lower().endswith((".pdb", ".debug", ".dwp")) or "/debug/" in path:
        return "símbolos de depuração"
    if name == "EpicOnlineServicesInstaller.exe":
        return "EOS: instalador do serviço Windows"
    if name == "xaudio2_9redist.dll":
        return "XAudio2 redistribuível"
    if "/eos/" in "/" + path or "EOSSDK" in name or "eos_bridge" in name or "eos-bridge" in name:
        return "EOS: SDK e integração"
    if "/dependencies/ggpo/" in "/" + path:
        return "GGPO-Next"
    if "/tools/rexglue/" in "/" + path:
        if SDK_VARIANT.fullmatch(name) or re.search(r"targets-(debug|relwithdebinfo)\.cmake$", name, re.I):
            return "ReXGlue: variantes de desenvolvimento"
        if "/linux-amd64/lib/" in path:
            variant = re.fullmatch(r"(.*?)(rd|d)\.(a|so)", path)
            if variant and variant[1] + "." + variant[3] in paths:
                return "ReXGlue: variantes de desenvolvimento"
        if name in ("rexglue", "rexglue.exe"):
            return "ReXGlue: gerador"
        if name.endswith((".dll", ".so")):
            return "ReXGlue: bibliotecas dinâmicas"
        if name.endswith((".a", ".lib")):
            return "ReXGlue: arquivos de link"
        return "ReXGlue: cabeçalhos, CMake e dados"
    if path.startswith(("source/tests/", "source/third_party/trg-launcher/docs/")):
        return "testes e documentação de desenvolvimento"
    if "source/tools/appimage/" in path:
        return "ferramentas AppImage"
    if path.startswith(("source/assets/launcher/", "assets/")):
        return "recursos do launcher"
    if path.startswith("source/"):
        return "fonte e configuração para instalação local"
    if name.startswith(("librex", "libc++")):
        return "ReXGlue e C++: runtime"
    if name == "libssf2t_hd_remix.so":
        return "Android: executável"
    if name == "libssf2t_android_launcher.so" or name.endswith(".dex"):
        return "Android: launcher e bytecode"
    return "outros"


def toolchain_component(path):
    parts = path.split("/")
    if path.startswith(("usr/lib/llvm", "usr/include/llvm")):
        return "LLVM"
    if path.startswith("opt/pwsh/"):
        return "PowerShell"
    if path.startswith("opt/cmake/"):
        return "CMake"
    if path.startswith(("usr/lib/gcc/", "usr/include/c++/")) or re.match(r"usr/bin/(x86_64-linux-gnu-)?(gcc|g\+\+|cpp)", path):
        return "GCC e bibliotecas C++"
    if path.startswith("usr/share/"):
        return "dados, documentação e licenças do sistema"
    if len(parts) > 1 and parts[0] in ("usr", "lib", "bin"):
        return "sistema Focal"
    return "outros"


def zip_rows(package):
    with zipfile.ZipFile(package) as archive:
        for entry in archive.infolist():
            if not entry.is_dir():
                path = entry.filename.partition("/")[2] if package.suffix == ".zip" else entry.filename
                yield path, entry.file_size, entry.compress_size, component(path)


def tar_rows(package):
    # Gzip has one continuous stream. Offsets reflect decoder read-ahead, so the
    # compressed counts per group are estimates, not independently encoded sizes.
    with package.open("rb") as raw, gzip.GzipFile(fileobj=raw) as stream:
        with tarfile.open(fileobj=stream, mode="r|") as archive:
            last = 0
            for entry in archive:
                if entry.isfile():
                    with archive.extractfile(entry) as content:
                        while content.read(1024 * 1024):
                            pass
                position = raw.tell()
                path = entry.name.removeprefix("./")
                yield path, entry.size if entry.isfile() else 0, position - last, toolchain_component(path)
                last = position


def squashfs_rows(package, unsquashfs):
    with package.open("rb") as stream:
        header = stream.read(4 * 1024 * 1024)
    # A magic string can also occur in the embedded ELF runtime. Accept only
    # a v4 superblock with a valid block size and bytes-used extent.
    offsets = (
        hit.start() for hit in re.finditer(b"hsqs", header)
        if hit.start() + 96 <= len(header)
    )
    for offset in offsets:
        sb = struct.unpack_from("<5I6H8Q", header, offset)
        if sb[8:10] == (1, 4) and 12 <= sb[6] <= 20 and sb[3] == 1 << sb[6] and 96 <= sb[12] <= package.stat().st_size - offset:
            break
    else:
        raise ValueError(f"Superbloco SquashFS inválido: {package}")
    command = [str(unsquashfs), "-lln", "-offset", str(offset), package.resolve().as_posix()]
    output = subprocess.check_output(command, text=True, encoding="utf-8")
    entries = []
    for line in output.splitlines():
        match = re.match(r"^-\S+\s+\S+\s+(\d+)\s+\S+\s+\S+\s+squashfs-root/(.+)$", line)
        if match:
            size, path = match.groups()
            entries.append((path, int(size)))
    paths = {path for path, _ in entries}
    for path, size in entries:
        yield path, size, None, component(path, paths)


def inventory(package, unsquashfs):
    groups = defaultdict(lambda: {"files": 0, "expanded": 0, "compressed": 0})
    if package.suffix.lower() == ".appimage":
        rows = squashfs_rows(package, unsquashfs)
        method = "SquashFS shared blocks; compressed size available for the whole file"
    elif package.name.endswith(".tar.gz"):
        rows = tar_rows(package)
        method = "gzip stream offsets; approximate distribution of compressed bytes"
    else:
        rows = zip_rows(package)
        method = "ZIP central directory; exact compressed entry sizes"
    for path, size, packed, key in rows:
        group = groups[key]
        group["files"] += 1
        group["expanded"] += size
        group["compressed"] = None if packed is None else group["compressed"] + packed
    if not groups:
        raise ValueError(f"Nenhum arquivo identificado: {package}")
    return {"package": package.name, "bytes": package.stat().st_size, "method": method, "components": groups}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--unsquashfs", type=Path, default=Path("unsquashfs"))
    parser.add_argument("packages", nargs="+", type=Path)
    args = parser.parse_args()
    report = [inventory(path, args.unsquashfs) for path in args.packages]
    print(json.dumps(report, indent=2, ensure_ascii=True))


if __name__ == "__main__":
    main()
