#!/usr/bin/env python3
"""One-click Release packaging script for SD_LoRA_Manager with Enigma Virtual Box.

Workflow:
1. (Optional) Build the Qt 6.12.1 Release target via CMake (--build).
2. Copy the built SD_LoRA_Manager.exe into the staging folder (default: E:\\windows\\Desktop\\slm).
3. Run windeployqt (--release --no-translations --no-opengl-sw --no-compiler-runtime).
4. Synchronize all deployed runtime files in the staging folder into evb.evb
   (excluding the host exe and *_boxed.exe), so newly added Qt DLLs/plugins are never missed.
5. Run enigmavbconsole.exe to generate the single-file executable.
6. Fix the Enigma Virtual Box 11.30 PE64 BASERELOC bug (trim trailing all-zero padding
   included in DataDirectory[5].Size that causes Windows ASLR to crash in ntdll).
7. (Optional) Verify the packed exe launches cleanly in an isolated empty temp directory.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from xml.sax.saxutils import escape as xml_escape


REPO_ROOT = Path(__file__).resolve().parent.parent

DEFAULT_BUILD_DIR = REPO_ROOT / "build" / "Desktop_Qt_6_12_1_MSVC2022_64bit_Release"
DEFAULT_BUILD_EXE = DEFAULT_BUILD_DIR / "SD_LoRA_Manager.exe"
DEFAULT_STAGING_DIR = Path(r"E:\windows\Desktop\slm")
DEFAULT_EVB_PROJECT = Path(r"E:\windows\Desktop\evb.evb")
DEFAULT_WINDEPLOYQT = Path(r"E:\tool\qt\6.12.1\msvc2022_64\bin\windeployqt.exe")
DEFAULT_EVB_CONSOLE = Path(r"E:\tool\Enigma Virtual Box\enigmavbconsole.exe")
DEFAULT_VCVARS64 = Path(r"E:\tool\VS2026\VC\Auxiliary\Build\vcvars64.bat")


def run_checked(cmd: list[str], cwd: Path | None = None, step_name: str = "") -> None:
    label = f"[{step_name}] " if step_name else ""
    print(f"{label}Running: {' '.join(cmd)}")
    proc = subprocess.run(cmd, cwd=str(cwd) if cwd else None)
    if proc.returncode != 0:
        raise RuntimeError(f"{label}Command failed with exit code {proc.returncode}")


def build_release(build_dir: Path, vcvars64: Path) -> None:
    if not build_dir.is_dir():
        raise FileNotFoundError(f"Release build directory not found: {build_dir}")
    if not vcvars64.is_file():
        raise FileNotFoundError(f"vcvars64.bat not found: {vcvars64}")

    qt_bin = DEFAULT_WINDEPLOYQT.parent
    extra_paths = [
        r"E:\tool\VS2026\VC\Tools\MSVC\14.51.36231\bin\Hostx64\x64",
        r"C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64",
        r"E:\tool\qt\Tools\QtCreator\bin\jom",
        r"E:\tool\qt\Tools\Ninja",
        str(qt_bin),
        r"E:\tool\cmake-3.29.0-windows-x86_64\bin",
    ]
    cmd_str = (
        f'call "{vcvars64}" >nul && '
        f'set "PATH={";".join(extra_paths)};%PATH%" && '
        f'cmake --build "{build_dir}" --target SD_LoRA_Manager -j 8'
    )
    run_checked(["cmd", "/c", cmd_str], step_name="build")


def render_evb_dir_entries(root: Path, rel_dir: Path, indent: int, exclude_root_names: set[str]) -> list[str]:
    pad = " " * indent
    entries: list[Path] = sorted(
        (root / rel_dir).iterdir(),
        key=lambda p: p.name.lower(),
    )
    lines: list[str] = []
    for entry in entries:
        if rel_dir == Path(".") and entry.name.lower() in exclude_root_names:
            continue
        if entry.is_dir():
            sub_lines = render_evb_dir_entries(root, rel_dir / entry.name, indent + 4, exclude_root_names)
            if not sub_lines:
                continue
            lines.extend([
                f"{pad}<File>",
                f"{pad}  <Type>3</Type>",
                f"{pad}  <Name>{xml_escape(entry.name)}</Name>",
                f"{pad}  <Action>0</Action>",
                f"{pad}  <OverwriteDateTime>False</OverwriteDateTime>",
                f"{pad}  <OverwriteAttributes>False</OverwriteAttributes>",
                f"{pad}  <HideFromDialogs>0</HideFromDialogs>",
                f"{pad}  <Files>",
                *sub_lines,
                f"{pad}  </Files>",
                f"{pad}</File>",
            ])
        elif entry.is_file():
            # Skip non-runtime artifacts if any exist in staging root
            if entry.suffix.lower() in {".pdb", ".lib", ".exp", ".evb", ".log"}:
                continue
            lines.extend([
                f"{pad}<File>",
                f"{pad}  <Type>2</Type>",
                f"{pad}  <Name>{xml_escape(entry.name)}</Name>",
                f"{pad}  <File>{xml_escape(str(entry))}</File>",
                f"{pad}  <ActiveX>False</ActiveX>",
                f"{pad}  <ActiveXInstall>False</ActiveXInstall>",
                f"{pad}  <Action>0</Action>",
                f"{pad}  <OverwriteDateTime>False</OverwriteDateTime>",
                f"{pad}  <OverwriteAttributes>False</OverwriteAttributes>",
                f"{pad}  <PassCommandLine>False</PassCommandLine>",
                f"{pad}  <HideFromDialogs>0</HideFromDialogs>",
                f"{pad}</File>",
            ])
    return lines


def sync_evb_project(
    evb_path: Path,
    input_exe: Path,
    output_exe: Path,
    staging_dir: Path,
) -> int:
    if not evb_path.is_file():
        raise FileNotFoundError(f"EVB project file not found: {evb_path}")

    with evb_path.open("r", encoding="utf-8-sig", newline="") as fh:
        content = fh.read()

    exclude_names = {
        input_exe.name.lower(),
        output_exe.name.lower(),
        "sd_lora_manager.exe",
        "sd_lora_manager_boxed.exe",
    }
    file_lines = render_evb_dir_entries(staging_dir, Path("."), indent=10, exclude_root_names=exclude_names)
    file_count = sum(1 for line in file_lines if line.strip() == "<Type>2</Type>")

    new_default_folder_block = "\r\n".join([
        "      <File>",
        "        <Type>3</Type>",
        "        <Name>%DEFAULT FOLDER%</Name>",
        "        <Action>0</Action>",
        "        <OverwriteDateTime>False</OverwriteDateTime>",
        "        <OverwriteAttributes>False</OverwriteAttributes>",
        "        <HideFromDialogs>0</HideFromDialogs>",
        "        <Files>",
        *file_lines,
        "        </Files>",
        "      </File>",
    ])

    content = re.sub(
        r"<InputFile>.*?</InputFile>",
        lambda _: f"<InputFile>{xml_escape(str(input_exe))}</InputFile>",
        content,
        count=1,
    )
    content = re.sub(
        r"<OutputFile>.*?</OutputFile>",
        lambda _: f"<OutputFile>{xml_escape(str(output_exe))}</OutputFile>",
        content,
        count=1,
    )

    pattern = re.compile(
        r"[ \t]*<File>\r?\n[ \t]*<Type>3</Type>\r?\n[ \t]*<Name>%DEFAULT FOLDER%</Name>.*?\r?\n[ \t]*</File>(?=\r?\n[ \t]*</Files>\r?\n[ \t]*</Files>)",
        re.S,
    )
    updated, count = pattern.subn(lambda _: new_default_folder_block, content, count=1)
    if count != 1:
        raise RuntimeError(f"Failed to locate %DEFAULT FOLDER% block in {evb_path}")

    with evb_path.open("w", encoding="utf-8-sig", newline="") as fh:
        fh.write(updated)
    print(f"[sync-evb] Synced {file_count} runtime files into {evb_path}")
    return file_count


def fix_pe_basereloc(exe_path: Path) -> tuple[int, int]:
    """Trim trailing all-zero padding inside PE64 DataDirectory[5] (BASERELOC).

    Enigma Virtual Box 11.30 can append 16 zero bytes inside BASERELOC Size in .enigma2.
    Under Windows ASLR, ntdll!LdrProcessRelocationBlockLongLong hits BlockSize == 0
    and crashes with STATUS_ACCESS_VIOLATION (0xC0000005) before main() runs.
    """
    data = bytearray(exe_path.read_bytes())
    pe_offset = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe_offset : pe_offset + 4] != b"PE\x00\x00":
        raise RuntimeError(f"Not a valid PE file: {exe_path}")

    opt_offset = pe_offset + 24
    magic = struct.unpack_from("<H", data, opt_offset)[0]
    if magic != 0x20B:
        raise RuntimeError(f"Expected PE32+ (x64) executable, got magic 0x{magic:x}")

    reloc_dir_offset = opt_offset + 112 + 5 * 8
    reloc_rva, reloc_size = struct.unpack_from("<II", data, reloc_dir_offset)
    if reloc_rva == 0 or reloc_size == 0:
        print("[fix-reloc] No BASERELOC directory present; skipping.")
        return reloc_size, reloc_size

    num_sections = struct.unpack_from("<H", data, pe_offset + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe_offset + 20)[0]
    sec_table_offset = opt_offset + opt_size

    raw_offset = None
    sec_name = ""
    for i in range(num_sections):
        sec_off = sec_table_offset + i * 40
        name = data[sec_off : sec_off + 8].rstrip(b"\x00").decode("ascii", errors="ignore")
        vsize, vrva, rsize, rptr = struct.unpack_from("<IIII", data, sec_off + 8)
        # Match by VirtualSize (EVB .enigma1 may have RawSize > VirtualSize).
        if vrva <= reloc_rva < vrva + vsize:
            raw_offset = rptr + (reloc_rva - vrva)
            sec_name = name
            break

    if raw_offset is None:
        raise RuntimeError(f"Could not map BASERELOC RVA 0x{reloc_rva:x} to a PE section")

    off = 0
    blocks = 0
    while off + 8 <= reloc_size:
        _, block_size = struct.unpack_from("<II", data, raw_offset + off)
        if block_size == 0:
            break
        if block_size < 8 or off + block_size > reloc_size:
            raise RuntimeError(
                f"Malformed relocation block in [{sec_name}] at +0x{off:x}: block_size=0x{block_size:x}"
            )
        off += block_size
        blocks += 1

    trailing = data[raw_offset + off : raw_offset + reloc_size]
    if off < reloc_size:
        if any(b != 0 for b in trailing):
            raise RuntimeError(
                f"Unexpected non-zero trailing bytes in BASERELOC at +0x{off:x}: {trailing.hex()}"
            )
        struct.pack_into("<I", data, reloc_dir_offset + 4, off)
        exe_path.write_bytes(data)
        print(
            f"[fix-reloc] Patched [{sec_name}] DataDirectory[5].Size: "
            f"0x{reloc_size:x} -> 0x{off:x} ({blocks} blocks, trimmed {len(trailing)} zero bytes)"
        )
    else:
        print(f"[fix-reloc] [{sec_name}] BASERELOC already clean: 0x{reloc_size:x} ({blocks} blocks)")

    return reloc_size, off


def verify_standalone_launch(boxed_exe: Path, wait_seconds: float = 10.0) -> None:
    tmp_dir = Path(tempfile.mkdtemp(prefix="sdlm_evb_verify_"))
    try:
        test_exe = tmp_dir / "SD_LoRA_Manager.exe"
        shutil.copy2(boxed_exe, test_exe)
        ps_script = (
            f'$p = Start-Process "{test_exe}" -PassThru; '
            f"$deadline = (Get-Date).AddSeconds({wait_seconds}); "
            "while ((Get-Date) -lt $deadline) { "
            "  Start-Sleep -Milliseconds 300; "
            "  $p.Refresh(); "
            "  if ($p.HasExited -or $p.MainWindowHandle -ne 0) { break } "
            "}; "
            "$p.Refresh(); "
            'Write-Output ("Exited=$($p.HasExited) HWND=$($p.MainWindowHandle) WS=$($p.WorkingSet64)"); '
            "if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep -Milliseconds 500 }"
        )
        proc = subprocess.run(
            ["powershell", "-NoProfile", "-Command", ps_script],
            capture_output=True,
            text=True,
        )
        out = proc.stdout.strip()
        print(f"[verify] {out}")
        if proc.returncode != 0:
            raise RuntimeError(f"Verification command failed: {proc.stderr.strip()}")
        if "Exited=False" not in out or "HWND=0" in out:
            raise RuntimeError(f"Standalone launch verification failed: {out}")
    finally:
        # Give Windows a brief moment to release file handles after Stop-Process.
        for _ in range(5):
            try:
                shutil.rmtree(tmp_dir)
                break
            except OSError:
                time.sleep(0.3)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Build/deploy/pack SD_LoRA_Manager into a single-file EVB executable."
    )
    parser.add_argument(
        "--build",
        action="store_true",
        help="Rebuild the Release target via CMake before packaging.",
    )
    parser.add_argument(
        "--build-dir",
        type=Path,
        default=DEFAULT_BUILD_DIR,
        help=f"CMake Release build directory (default: {DEFAULT_BUILD_DIR})",
    )
    parser.add_argument(
        "--build-exe",
        type=Path,
        default=None,
        help=f"Path to built SD_LoRA_Manager.exe (default: <build-dir>\\SD_LoRA_Manager.exe)",
    )
    parser.add_argument(
        "--staging-dir",
        type=Path,
        default=DEFAULT_STAGING_DIR,
        help=f"windeployqt staging directory (default: {DEFAULT_STAGING_DIR})",
    )
    parser.add_argument(
        "--evb-project",
        type=Path,
        default=DEFAULT_EVB_PROJECT,
        help=f"Enigma Virtual Box .evb project path (default: {DEFAULT_EVB_PROJECT})",
    )
    parser.add_argument(
        "--output-exe",
        type=Path,
        default=None,
        help="Output boxed executable path (default: <staging-dir>\\SD_LoRA_Manager_boxed.exe)",
    )
    parser.add_argument(
        "--windeployqt",
        type=Path,
        default=DEFAULT_WINDEPLOYQT,
        help=f"Path to windeployqt.exe (default: {DEFAULT_WINDEPLOYQT})",
    )
    parser.add_argument(
        "--evb-console",
        type=Path,
        default=DEFAULT_EVB_CONSOLE,
        help=f"Path to enigmavbconsole.exe (default: {DEFAULT_EVB_CONSOLE})",
    )
    parser.add_argument(
        "--vcvars64",
        type=Path,
        default=DEFAULT_VCVARS64,
        help=f"Path to vcvars64.bat for --build (default: {DEFAULT_VCVARS64})",
    )
    parser.add_argument(
        "--skip-windeployqt",
        action="store_true",
        help="Skip running windeployqt (reuse existing DLLs in staging dir).",
    )
    parser.add_argument(
        "--skip-verify",
        action="store_true",
        help="Skip isolated standalone launch verification.",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()

    build_exe = args.build_exe or (args.build_dir / "SD_LoRA_Manager.exe")
    staging_dir: Path = args.staging_dir
    staged_exe = staging_dir / "SD_LoRA_Manager.exe"
    output_exe = args.output_exe or (staging_dir / "SD_LoRA_Manager_boxed.exe")

    if args.build:
        build_release(args.build_dir, args.vcvars64)

    if not build_exe.is_file():
        raise FileNotFoundError(f"Built executable not found: {build_exe}")
    if not args.evb_console.is_file():
        raise FileNotFoundError(f"enigmavbconsole.exe not found: {args.evb_console}")

    staging_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(build_exe, staged_exe)
    print(f"[stage] Copied {build_exe} -> {staged_exe} ({staged_exe.stat().st_size:,} bytes)")

    if not args.skip_windeployqt:
        if not args.windeployqt.is_file():
            raise FileNotFoundError(f"windeployqt.exe not found: {args.windeployqt}")
        run_checked(
            [
                str(args.windeployqt),
                "--release",
                "--no-translations",
                "--no-opengl-sw",
                "--no-compiler-runtime",
                staged_exe.name,
            ],
            cwd=staging_dir,
            step_name="windeployqt",
        )

    sync_evb_project(args.evb_project, staged_exe, output_exe, staging_dir)

    run_checked([str(args.evb_console), str(args.evb_project)], step_name="evb")
    if not output_exe.is_file():
        raise FileNotFoundError(f"Expected packed output not found: {output_exe}")

    fix_pe_basereloc(output_exe)

    if not args.skip_verify:
        verify_standalone_launch(output_exe)

    size_mb = output_exe.stat().st_size / (1024 * 1024)
    print(f"[done] Packaged executable ready: {output_exe} ({size_mb:.2f} MB)")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"[error] {exc}", file=sys.stderr)
        sys.exit(1)
