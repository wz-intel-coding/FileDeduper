#!/usr/bin/env python3
"""把 Release 构建打包成可上传到 GitHub Releases 的 zip。

用法（在项目根目录或任意目录执行）：
    python scripts/package_release.py
    python scripts/package_release.py --qt-bin C:/Qt/6.11.1/msvc2022_64/bin

步骤：
1. 调用 cmake --build 构建 Release（可用 --no-build 跳过）
2. 复制 FileDeduperGui.exe 与 FileDeduper.exe 到临时打包目录
3. 调用 windeployqt 复制 Qt 开源运行库、平台插件与中文翻译
4. 复制 README / LICENSES
5. 生成 dist/FileDeduper-<version>-win64.zip 及 .sha256
"""

from __future__ import annotations

import argparse
import hashlib
import re
import shutil
import subprocess
import sys
from pathlib import Path


def find_version(root: Path) -> str:
    header = root / "include" / "dedicated" / "version.h"
    if header.exists():
        match = re.search(r'FILEDEDUPER_VERSION\s+"([^"]+)"', header.read_text(encoding="utf-8"))
        if match:
            return match.group(1)
    return "2.0.0"


def find_windeployqt(root: Path, qt_bin: str | None) -> Path:
    if qt_bin:
        candidate = Path(qt_bin) / ("windeployqt.exe" if sys.platform == "win32" else "windeployqt")
        if candidate.exists():
            return candidate
        raise SystemExit(f"未找到 windeployqt: {candidate}")

    qmake = shutil.which("qmake") or shutil.which("qmake6")
    if qmake:
        candidate = Path(qmake).resolve().parent / "windeployqt.exe"
        if candidate.exists():
            return candidate

    raise SystemExit("未找到 windeployqt，请通过 --qt-bin 指定 Qt 的 bin 目录（例如 C:/Qt/6.11.1/msvc2022_64/bin）")


def copy_tree_contents(src: Path, dst: Path) -> None:
    dst.mkdir(parents=True, exist_ok=True)
    for item in src.iterdir():
        target = dst / item.name
        if item.is_dir():
            shutil.copytree(item, target, dirs_exist_ok=True)
        else:
            shutil.copy2(item, target)


def sha256_of(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description="Package FileDeduper for GitHub Releases")
    parser.add_argument("--build-dir", default="build", help="CMake build directory (default: build)")
    parser.add_argument("--config", default="Release", help="Build config (default: Release)")
    parser.add_argument("--qt-bin", default=None, help="Qt bin directory containing windeployqt")
    parser.add_argument("--output-dir", default="dist", help="Output directory (default: dist)")
    parser.add_argument("--no-build", action="store_true", help="Skip cmake --build step")
    args = parser.parse_args()

    root = Path(__file__).resolve().parent.parent
    version = find_version(root)
    build_dir = (root / args.build_dir).resolve()
    output_dir = (root / args.output_dir).resolve()

    gui_exe_name = "FileDeduperGui.exe" if sys.platform == "win32" else "FileDeduperGui"
    cli_exe_name = "FileDeduper.exe" if sys.platform == "win32" else "FileDeduper"

    if not args.no_build:
        print(f"[1/5] 构建 {args.config} ...")
        result = subprocess.run(["cmake", "--build", str(build_dir), "--config", args.config], cwd=root)
        if result.returncode != 0:
            raise SystemExit("构建失败，已中止打包。")

    config_dir = build_dir / args.config
    gui_exe = config_dir / gui_exe_name
    cli_exe = config_dir / cli_exe_name
    if not gui_exe.exists() or not cli_exe.exists():
        raise SystemExit(f"未找到 Release 产物：{gui_exe} / {cli_exe}，请先构建 Release。")

    windeployqt = find_windeployqt(root, args.qt_bin)
    package_name = f"FileDeduper-{version}-win64"
    staging_dir = output_dir / package_name
    zip_path = output_dir / f"{package_name}.zip"
    sha_path = output_dir / f"{package_name}.zip.sha256"

    print(f"[2/5] 准备打包目录 {staging_dir}")
    output_dir.mkdir(parents=True, exist_ok=True)
    if staging_dir.exists():
        shutil.rmtree(staging_dir)
    staging_dir.mkdir(parents=True)

    shutil.copy2(gui_exe, staging_dir / gui_exe_name)
    shutil.copy2(cli_exe, staging_dir / cli_exe_name)

    print(f"[3/5] 部署 Qt 运行库：{windeployqt}")
    deploy_result = subprocess.run(
        [str(windeployqt), "--release", "--translations", "zh_CN", str(staging_dir / gui_exe_name)],
        cwd=root,
    )
    if deploy_result.returncode != 0:
        raise SystemExit("windeployqt 执行失败，已中止打包。")

    print("[4/5] 复制 README、图标与许可")
    readme = root / "README.md"
    if readme.exists():
        shutil.copy2(readme, staging_dir / "README.md")
    icon_png = root / "resources" / "app.png"
    if icon_png.exists():
        (staging_dir / "resources").mkdir(exist_ok=True)
        shutil.copy2(icon_png, staging_dir / "resources" / "app.png")
    licenses_dir = root / "LICENSES"
    if licenses_dir.exists():
        copy_tree_contents(licenses_dir, staging_dir / "LICENSES")

    print("[5/5] 生成 zip 与校验文件")
    if zip_path.exists():
        zip_path.unlink()
    shutil.make_archive(str(output_dir / package_name), "zip", root_dir=str(output_dir), base_dir=package_name)
    digest = sha256_of(zip_path)
    sha_path.write_text(f"{digest}  {zip_path.name}\n", encoding="utf-8")

    file_count = sum(1 for _ in staging_dir.rglob("*") if _.is_file())
    size_mb = zip_path.stat().st_size / (1024 * 1024)
    print()
    print(f"打包完成：{zip_path}")
    print(f"目录内容：{staging_dir}（{file_count} 个文件）")
    print(f"压缩包大小：{size_mb:.2f} MB")
    print(f"SHA256：{digest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
