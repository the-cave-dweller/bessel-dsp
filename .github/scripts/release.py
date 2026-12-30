# SPDX-License-Identifier: GPL-3.0-only
"""Collect one complete, tested build and publish a new version once."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

APP = "BesselDSP"
PREFIX = "bessel-dsp"
REPO = "the-cave-dweller/bessel-dsp"
ROOT = Path(__file__).resolve().parents[2]
TARGETS = [
    ("Debian 13 / FuriOS", "debian", "arm64"),
    ("Debian 13", "debian", "amd64"),
    ("Alpine 3.25 / postmarketOS", "alpine", "aarch64"),
    ("Alpine 3.25 / postmarketOS", "alpine", "x86_64"),
    ("Fedora 45", "fedora", "aarch64"),
    ("Fedora 45", "fedora", "x86_64"),
    ("Arch Linux", "arch", "x86_64"),
]


def get_version():
    version = (ROOT/"VERSION").read_text().strip()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise SystemExit("Expected a numeric major.minor.patch version")
    return version


def only(folder, pattern):
    files = list(folder.glob(pattern))
    if len(files) != 1 or not files[0].is_file() or files[0].is_symlink() or not files[0].stat().st_size:
        raise SystemExit(f"Expected one nonempty file for {folder}/{pattern}")
    return files[0]


def collect(source, out, version, tag):
    base = f"https://github.com/{REPO}/releases/download/{tag}"
    notes = [
        "System-wide audio effects for Linux phones and desktops, powered by the JamesDSP engine.", "",
        "Choose **GTK 4 with libadwaita** for Phosh or GNOME, or **Qt Quick** for Plasma Mobile or Plasma.",
        "Install one package for your system.", "",
        "| Linux | CPU | libadwaita | Qt Quick |", "| --- | --- | --- | --- |",
    ]
    changes = ROOT / "docs" / "releases" / f"{version}.md"
    if changes.is_file():
        notes = [changes.read_text(encoding="utf-8").strip(), "", "## Downloads / Descargas", ""] + notes
    installer = ROOT/"tools/install.sh"
    shutil.copyfile(installer, out/"install.sh")
    for system, distro, cpu in TARGETS:
        folder = source / (f"bessel-dsp-{cpu}" if distro == "debian" else f"bessel-dsp-{distro}-{cpu}")
        if distro == "debian" and only(folder, "install.sh").read_bytes() != installer.read_bytes():
            raise SystemExit("The bundled Debian installer differs from the checkout")
        links = []
        for ui in ("gtk", "qt"):
            stem = f"{PREFIX}-{ui}"
            pattern = {
                "debian": f"{stem}_{version}_{cpu}.deb",
                "alpine": f"{stem}-{version}-r*.apk",
                "fedora": f"{stem}-{version}-*.fc45.{cpu}.rpm",
                "arch": f"{stem}-{version}-*-{cpu}.pkg.tar.zst",
            }[distro]
            package = only(folder, pattern)
            name = package.name if distro != "alpine" else f"{package.stem}-{cpu}.apk"
            shutil.copyfile(package, out/name)
            links.append(f"[Download]({base}/{name})")
            if distro == "debian":
                debug = only(folder, f"{stem}-dbgsym_{version}_{cpu}.deb")
                shutil.copyfile(debug, out/debug.name)
        notes.append(f"| {system} | {cpu} | {links[0]} | {links[1]} |")

    notes.extend(["", f"For Debian, save [install.sh]({base}/install.sh) next to the desired package.",
              "Run `sh install.sh gtk` or `sh install.sh qt`. Debug symbols are optional."])
    notes.extend(["", f"[SHA256SUMS]({base}/SHA256SUMS) · [Español](https://github.com/{REPO}/blob/main/README.es.md)"])
    with (out/"SHA256SUMS").open("w", encoding="utf-8") as manifest:
        for asset in sorted(out.iterdir()):
            if asset.name != "SHA256SUMS":
                digest = hashlib.sha256(asset.read_bytes()).hexdigest()
                print(f"{digest}  {asset.name}", file=manifest)
    subprocess.run(["sha256sum", "--check", "SHA256SUMS"], cwd=out, check=True)
    return "\n".join(notes)


def publish(source, dry_run):
    version = get_version()
    tag = version
    ref = os.environ.get("GITHUB_REF", "")
    if ref.startswith("refs/tags/"):
        tag = ref.removeprefix("refs/tags/")
        if tag not in (version, "v"+version):
            raise SystemExit("Tag and application version differ")
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        notes = collect(source, out, version, tag)
        if dry_run:
            print(notes)
            return
        if os.environ["GITHUB_REPOSITORY"] != REPO or (
                ref != "refs/heads/main" and not ref.startswith("refs/tags/")):
            raise SystemExit("Releases require main or a matching version tag in the project repository")
        sha = os.environ["GITHUB_SHA"]
        if subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip() != sha:
            raise SystemExit("Checkout does not match the tested commit")
        releases = subprocess.check_output(
            ["gh", "api", f"repos/{REPO}/releases", "--paginate",
             "--jq", '.[] | [.tag_name, .draft] | @tsv'], text=True)
        for row in releases.splitlines():
            name, draft = row.split("\t")
            if name in (version, "v"+version):
                if draft == "true":
                    raise SystemExit(f"Review the existing draft for {name} before retrying")
                print(f"{APP} {version} is already public. Keeping its original downloads.")
                return
        tags = subprocess.check_output(
            ["gh", "api", f"repos/{REPO}/tags", "--paginate",
             "--jq", '.[] | [.name, .commit.sha] | @tsv'], text=True)
        for row in tags.splitlines():
            name, commit = row.split("\t")
            if name in (version, "v"+version):
                if commit != sha:
                    raise SystemExit(f"Existing tag {name} points to another commit")
                tag = name
                notes = notes.replace(f"/download/{version}/", f"/download/{name}/")
        # gh uploads all assets to a draft before making the release public.
        subprocess.run(["gh", "release", "create", tag, "--repo", REPO, "--target", sha,
                        "--title", f"{APP} {version}", "--notes-file", "-",
                        *sorted(out.iterdir())], input=notes, text=True, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("artifacts", type=Path)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    publish(args.artifacts, args.dry_run)
