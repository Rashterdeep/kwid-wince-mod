#!/usr/bin/env python3
"""Safe MN2 9.1.3 LGU Package Builder — Renault Kwid MediaNav (LAN5200WR2)

Builds TWO minimal-diff, round-trip-verified LGU packages strictly from YOUR
official Renault 9.1.3 `upgrade.lgu` (never hand-crafts an LGU from scratch!):

  out/INSTALL/upgrade.lgu     — Adds <Card4>/KWID/* + safe NNGNAVI.EXE wrapper (KWIDBOOT.EXE v2.0)
                                preserving the exact official 9.1.3 NNGNAVI.EXE as NNGNAVI_stock.exe.
  out/UNINSTALL/downgrade.lgu — Exact inverse: restores byte-identical official 9.1.3 NNGNAVI.EXE.
                                (Rename to `upgrade.lgu` when flashing on the unit.)

NON-NEGOTIABLE SAFETY GUARDS:
  - Requires official 9.1.3 `upgrade.lgu` + real `lgu2dir` / `dir2lgu` tools.
  - Verifies extracted Version_Info.txt starts with "9.1.3" (aborts on anything else).
  - Detects exact Storage Card4 folder naming directly from the official tree (never guesses).
  - Hard-blocks NK.BIN, NB.BIN, NA.BIN, AppMain.exe, MicomManager.exe, UpgradeManager.exe,
    Blue.exe, Version_Info.txt, device.nng, and any \\Storage Card\\ file.
  - Re-extracts BOTH built LGUs with `lgu2dir` and verifies every file path, size, and SHA-256.
  - Writes out/DIFF_REPORT.txt with full hashes for review BEFORE flashing in your car.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

FORBIDDEN_FILENAMES = {
    "nk.bin", "nb.bin", "na.bin", "appmain.exe", "micommanager.exe",
    "upgrademanager.exe", "blue.exe", "version_info.txt", "device.nng",
    "radparam.bin", "codechecker.exe", "ulc_launcher.exe",
}
SKIP_DIRS_FROM_ZIP = {"music", "video", "movies"}
SKIP_FILES_FROM_ZIP = {"tiles.pak", "roads.pak", "nowplaying.txt"}
INSTALL_VERSION_MARKER = "KWID-v11.3-MN2-9.1.3\n"
INSTALL_CONTENT_NAME = "KWID_INSTALL_913"
RESTORE_CONTENT_NAME = "KWID_RESTORE_913"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def collect_tree(root: Path) -> dict[str, tuple[int, str]]:
    out: dict[str, tuple[int, str]] = {}
    for p in sorted(root.rglob("*")):
        if p.is_file():
            rel = p.relative_to(root).as_posix()
            out[rel] = (p.stat().st_size, sha256_file(p))
    return out


def check_no_forbidden(tree: dict[str, tuple[int, str]], label: str) -> None:
    for rel in tree:
        low = rel.lower()
        name = low.rsplit("/", 1)[-1]
        if name in FORBIDDEN_FILENAMES:
            sys.exit(f"SAFETY ABORT [{label}]: forbidden stock system file found: {rel}")
        parts = low.split("/")
        top = parts[0]
        # Never flash anything into \Storage Card\ (OS partition) or \Storage Card2\ (BT/radio/settings)
        if top in {"storage card", "storagecard", "storage card2", "storagecard2"}:
            sys.exit(f"SAFETY ABORT [{label}]: forbidden partition target: {rel}")


def find_file_ci(root: Path, suffix_parts: list[str]) -> Path | None:
    want = [s.lower() for s in suffix_parts]
    matches = []
    for p in root.rglob("*"):
        if not p.is_file():
            continue
        parts = [x.lower() for x in p.relative_to(root).parts]
        if len(parts) >= len(want) and parts[-len(want):] == want:
            matches.append(p)
    if len(matches) == 1:
        return matches[0]
    if len(matches) > 1:
        sys.exit(f"ABORT: ambiguous match for {'/'.join(suffix_parts)}: {matches}")
    return None


def run_cmd(cmd: list[str]) -> None:
    print("  $", " ".join(cmd))
    subprocess.check_call(cmd)


def main() -> None:
    ap = argparse.ArgumentParser(description="Build safe MN2 9.1.3 INSTALL/UNINSTALL LGUs")
    ap.add_argument("--official-lgu", required=True, help="Path to official Renault 9.1.3 upgrade.lgu")
    ap.add_argument("--kwid-zip", required=True, help="Path to kwid-usb-pack.zip (v11.3+)")
    ap.add_argument("--lgu2dir", default="lgu2dir", help="Path to lgu2dir executable")
    ap.add_argument("--dir2lgu", default="dir2lgu", help="Path to dir2lgu executable")
    ap.add_argument("--out-dir", default="lgu_out", help="Output directory")
    ap.add_argument("--work-dir", default="lgu_work", help="Temporary working directory")
    args = ap.parse_args()

    official_lgu = Path(args.official_lgu).resolve()
    kwid_zip = Path(args.kwid_zip).resolve()
    out_dir = Path(args.out_dir).resolve()
    work_dir = Path(args.work_dir).resolve()

    if not official_lgu.is_file():
        sys.exit(f"ERROR: official upgrade.lgu not found: {official_lgu}")
    if not kwid_zip.is_file():
        sys.exit(f"ERROR: kwid-usb-pack.zip not found: {kwid_zip}")
    for tool in (args.lgu2dir, args.dir2lgu):
        if shutil.which(tool) is None and not Path(tool).is_file():
            sys.exit(
                f"ERROR: tool '{tool}' not found.\n"
                "Download lgu2dir/dir2lgu from https://github.com/m-a-x-s-e-e-l-i-g/LGU-file-tools "
                "and put them in this folder or on PATH."
            )

    if work_dir.exists():
        shutil.rmtree(work_dir)
    official_dir = work_dir / "official_913"
    install_tree = work_dir / "install_tree"
    downgrade_tree = work_dir / "downgrade_tree"
    verify_install = work_dir / "verify_install"
    verify_downgrade = work_dir / "verify_downgrade"
    for d in (official_dir, install_tree, downgrade_tree, verify_install, verify_downgrade):
        d.mkdir(parents=True, exist_ok=True)

    print("[1/6] Extracting official 9.1.3 upgrade.lgu...")
    run_cmd([args.lgu2dir, str(official_lgu), str(official_dir)])

    print("[2/6] Verifying firmware version == 9.1.3 and detecting partition layout...")
    ver_file = find_file_ci(official_dir, ["Version_Info.txt"])
    if not ver_file:
        sys.exit(
            "SAFETY ABORT: Version_Info.txt not found inside extracted upgrade.lgu.\n"
            "Make sure you supplied the full official MN2 9.1.3 upgrade.lgu."
        )
    ver_text = ver_file.read_text(encoding="ascii", errors="ignore").strip()
    print(f"  Detected Version_Info.txt = {ver_text!r} ({ver_file.relative_to(official_dir)})")
    if not ver_text.startswith("9.1.3"):
        sys.exit(f"SAFETY ABORT: expected firmware 9.1.3, found {ver_text!r}!")

    stock_nng = find_file_ci(official_dir, ["NNG", "NNGNAVI.EXE"])
    if not stock_nng:
        sys.exit(
            "SAFETY ABORT: NNG/NNGNAVI.EXE not found inside extracted official 9.1.3 LGU.\n"
            "Send me the top-level directory listing of lgu_work/official_913/ so we can match it safely."
        )
    rel_nng = stock_nng.relative_to(official_dir)
    # Example: Storage Card4/NNG/NNGNAVI.EXE -> card4_prefix = Storage Card4
    if len(rel_nng.parts) < 3:
        sys.exit(f"SAFETY ABORT: unexpected NNGNAVI.EXE path inside official LGU: {rel_nng}")
    card4_rel = Path(*rel_nng.parts[:-2])
    nng_rel = Path(*rel_nng.parts[:-1])
    print(f"  Detected Card4 prefix = '{card4_rel.as_posix()}', NNG dir = '{nng_rel.as_posix()}'")
    if "card4" not in card4_rel.as_posix().lower():
        sys.exit(f"SAFETY ABORT: expected Card4 partition in path, got '{card4_rel.as_posix()}'!")

    stock_nng_size = stock_nng.stat().st_size
    stock_nng_hash = sha256_file(stock_nng)
    print(f"  Official NNGNAVI.EXE: {stock_nng_size} B, sha256={stock_nng_hash}")

    print("[3/6] Building minimal-diff INSTALL tree and exact-inverse DOWNGRADE tree...")
    kwid_dst = install_tree / card4_rel / "KWID"
    kwid_dst.mkdir(parents=True, exist_ok=True)
    kwidboot_bytes: bytes | None = None

    with zipfile.ZipFile(kwid_zip, "r") as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            arc = info.filename.replace("\\", "/").lstrip("/")
            parts = arc.split("/")
            low_parts = [p.lower() for p in parts]
            if any(p in SKIP_DIRS_FROM_ZIP for p in low_parts[:-1]):
                continue
            if low_parts[-1] in SKIP_FILES_FROM_ZIP:
                continue
            if arc.upper() == "KWIDBOOT.EXE":
                kwidboot_bytes = z.read(info)
            # Root EXEs -> <Card4>/KWID/<EXE>, KWID/* -> <Card4>/KWID/*
            if len(parts) >= 2 and parts[0].upper() == "KWID":
                target = kwid_dst / Path(*parts[1:])
            else:
                target = kwid_dst / Path(*parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(z.read(info))

    if not kwidboot_bytes:
        sys.exit("ERROR: KWIDBOOT.EXE not found inside kwid-usb-pack.zip! Download v11.3+.")

    # Write version marker so we can always verify installed state on the unit
    (kwid_dst / "INSTALLED_VERSION.txt").write_text(INSTALL_VERSION_MARKER, encoding="ascii")

    # Install safe NNGNAVI.EXE wrapper while keeping byte-identical official NNGNAVI_stock.exe
    inst_nng_dir = install_tree / nng_rel
    inst_nng_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(stock_nng, inst_nng_dir / "NNGNAVI_stock.exe")
    (inst_nng_dir / "NNGNAVI.EXE").write_bytes(kwidboot_bytes)

    # Exact-inverse downgrade tree: restores byte-identical official NNGNAVI.EXE
    down_nng_dir = downgrade_tree / nng_rel
    down_nng_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(stock_nng, down_nng_dir / "NNGNAVI.EXE")

    inst_map = collect_tree(install_tree)
    down_map = collect_tree(downgrade_tree)
    check_no_forbidden(inst_map, "INSTALL")
    check_no_forbidden(down_map, "DOWNGRADE")

    # Sanity check: byte-identical NNGNAVI_stock.exe == official NNGNAVI.EXE == downgrade NNGNAVI.EXE
    assert inst_map[(nng_rel / "NNGNAVI_stock.exe").as_posix()] == (stock_nng_size, stock_nng_hash)
    assert down_map[(nng_rel / "NNGNAVI.EXE").as_posix()] == (stock_nng_size, stock_nng_hash)

    print("[4/6] Packing INSTALL/upgrade.lgu and UNINSTALL/downgrade.lgu (MN2 mode)...")
    inst_out_dir = out_dir / "INSTALL"
    down_out_dir = out_dir / "UNINSTALL"
    inst_out_dir.mkdir(parents=True, exist_ok=True)
    down_out_dir.mkdir(parents=True, exist_ok=True)
    inst_lgu = inst_out_dir / "upgrade.lgu"
    down_lgu = down_out_dir / "downgrade.lgu"

    run_cmd([args.dir2lgu, "-p", "m2", INSTALL_CONTENT_NAME, str(install_tree), str(inst_lgu)])
    run_cmd([args.dir2lgu, "-p", "m2", RESTORE_CONTENT_NAME, str(downgrade_tree), str(down_lgu)])

    print("[5/6] Round-trip verifying BOTH built LGU files...")
    run_cmd([args.lgu2dir, str(inst_lgu), str(verify_install)])
    run_cmd([args.lgu2dir, str(down_lgu), str(verify_downgrade)])

    v_inst_map = collect_tree(verify_install)
    v_down_map = collect_tree(verify_downgrade)
    check_no_forbidden(v_inst_map, "VERIFY_INSTALL")
    check_no_forbidden(v_down_map, "VERIFY_DOWNGRADE")

    if v_inst_map != inst_map:
        sys.exit("ROUND-TRIP FAIL: re-extracted INSTALL/upgrade.lgu differs from install_tree!")
    if v_down_map != down_map:
        sys.exit("ROUND-TRIP FAIL: re-extracted UNINSTALL/downgrade.lgu differs from downgrade_tree!")

    print("[6/6] Writing DIFF_REPORT.txt...")
    report_path = out_dir / "DIFF_REPORT.txt"
    lines = [
        "=== KWID MEDIANAV MN2 9.1.3 LGU BUILD & ROUND-TRIP REPORT ===",
        f"Official LGU: {official_lgu.name} ({official_lgu.stat().st_size} B, sha256={sha256_file(official_lgu)})",
        f"Official Version_Info.txt: {ver_text}",
        f"Detected Card4 prefix: {card4_rel.as_posix()}",
        f"Detected NNG dir: {nng_rel.as_posix()}",
        f"Official NNGNAVI.EXE: {stock_nng_size} B, sha256={stock_nng_hash}",
        "",
        f"BUILT INSTALL/upgrade.lgu: {inst_lgu.stat().st_size} B, sha256={sha256_file(inst_lgu)}",
        f"  Content name: {INSTALL_CONTENT_NAME}  (MN2 preset: -p m2)",
        f"  Files: {len(inst_map)} (round-trip SHA-256: EXACT MATCH)",
        f"  Forbidden system/boot/AppMain files: 0",
        "",
        "--- INSTALL DIFF VS OFFICIAL 9.1.3 ---",
    ]
    for rel, (sz, h) in inst_map.items():
        tag = "MODIFIED (safe wrapper)" if rel.lower().endswith("nng/nngnavi.exe") else (
            "COPIED (exact official stock)" if rel.lower().endswith("nngnavi_stock.exe") else "ADDED"
        )
        lines.append(f"  [{tag}] {rel} ({sz} B) sha256={h}")

    lines += [
        "",
        f"BUILT UNINSTALL/downgrade.lgu: {down_lgu.stat().st_size} B, sha256={sha256_file(down_lgu)}",
        f"  Content name: {RESTORE_CONTENT_NAME}  (MN2 preset: -p m2)",
        f"  Files: {len(down_map)} (round-trip SHA-256: EXACT MATCH)",
        f"  Forbidden system/boot/AppMain files: 0",
        "",
        "--- DOWNGRADE DIFF (EXACT INVERSE) ---",
    ]
    for rel, (sz, h) in down_map.items():
        lines.append(f"  [RESTORED byte-identical stock] {rel} ({sz} B) sha256={h}")

    lines += [
        "",
        "NOTE: To completely remove <Card4>/KWID/ after flashing downgrade.lgu (renamed to upgrade.lgu),",
        "      tap STOCK.EXE -> UNINSTALL + BACK TO STOCK (strictly deletes ONLY \\Storage Card4\\KWID\\).",
        "",
        "=== ROUND-TRIP VERIFICATION PASSED ===",
        "STOP: Review (or send back) this DIFF_REPORT.txt BEFORE flashing on your car!",
    ]
    report_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    print(f"\nSUCCESS! Output written to:\n  {inst_lgu}\n  {down_lgu}\n  {report_path}")
    print("STOP: Review/share DIFF_REPORT.txt BEFORE flashing on your car.")


if __name__ == "__main__":
    main()
