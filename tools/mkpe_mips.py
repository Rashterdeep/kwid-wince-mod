#!/usr/bin/env python3
"""Build a WinCE 6 MIPS32 little-endian PE (machine 0x0166, subsystem 9, base 0x10000) from C.

Usage:
    python3 mkpe_mips.py OUT.EXE src.c IMPORT1 IMPORT2 ...

All imports are resolved by name from COREDLL.dll via IAT[] in the exact order listed.
No Windows CE SDK required; uses clang-18, ld.lld-18, llvm-objcopy-18, and llvm-readelf-18.
"""
import os
import struct
import subprocess
import sys
import tempfile


def build_pe(
    out_path: str,
    src_paths: list[str],
    imports: list[str],
    include_dirs: list[str] | None = None,
    defines: list[str] | None = None,
    opt_level: str = "-Os",
) -> None:
    base = 0x00010000
    text_rva = 0x1000
    impsz = 0x800  # generous space for IAT + ILT + Import Descriptor + Hint/Name table

    with tempfile.TemporaryDirectory() as tmp:
        obj_paths = []
        ld_path = os.path.join(tmp, "prog.ld")
        elf_path = os.path.join(tmp, "prog.elf")
        bin_path = os.path.join(tmp, "prog.bin")

        common_flags = [
            "clang",
            "--target=mipsel-none-elf",
            "-mcpu=mips32",
            "-EL",
            "-msoft-float",
            "-fno-pic",
            "-mno-abicalls",
            "-G", "0",
            opt_level,
            "-ffreestanding",
            "-fno-builtin",
            "-fshort-wchar",
            "-fno-exceptions",
            "-fno-unwind-tables",
            "-fno-asynchronous-unwind-tables",
            "-Wall",
        ]
        for inc in (include_dirs or []):
            common_flags += ["-I", inc]
        for d in (defines or []):
            common_flags += ["-D", d]

        for idx, src_path in enumerate(src_paths):
            obj_path = os.path.join(tmp, f"prog_{idx}.o")
            subprocess.check_call(common_flags + ["-c", src_path, "-o", obj_path])
            obj_paths.append(obj_path)

        iat_va = base + text_rva
        code_va = base + text_rva + impsz

        ld_script = f"""ENTRY(entry)
SECTIONS {{
  . = {code_va:#x};
  .text : {{
    *(.text.entry)
    *(.text*)
    *(.rodata*)
    *(.srodata*)
    *(.data*)
    *(.sdata*)
  }}
  .bss (NOLOAD) : {{
    . = ALIGN(4);
    __bss_start = .;
    *(.bss*)
    *(.sbss*)
    *(COMMON)
    . = ALIGN(4);
    __bss_end = .;
  }}
  /DISCARD/ : {{
    *(.MIPS.abiflags)
    *(.reginfo)
    *(.pdr)
    *(.comment)
    *(.note*)
    *(.eh_frame*)
  }}
}}
"""
        with open(ld_path, "w") as f:
            f.write(ld_script)

        subprocess.check_call([
            "ld.lld-18",
            "-T", ld_path,
            f"--defsym=IAT={iat_va:#x}",
            *obj_paths,
            "-o", elf_path,
            "-static",
            "-nostdlib",
        ])

        undef_out = subprocess.check_output(
            ["llvm-readelf-18", "-s", elf_path], text=True
        )
        undefs = [ln for ln in undef_out.splitlines() if " UND " in ln and not ln.strip().endswith(" UND")]
        if undefs:
            raise RuntimeError("Undefined symbols:\n" + "\n".join(undefs))

        subprocess.check_call([
            "llvm-objcopy-18",
            "-O", "binary",
            "-j", ".text",
            elf_path,
            bin_path,
        ])

        readelf_out = subprocess.check_output(
            ["llvm-readelf-18", "-S", elf_path], text=True
        )
        bss_end_va = code_va
        for line in readelf_out.splitlines():
            if " .bss " in line:
                parts = line.split()
                idx = parts.index(".bss")
                # Name Type Address Off Size ...
                addr = int(parts[idx + 2], 16)
                size = int(parts[idx + 4], 16)
                bss_end_va = addr + size
                break

        with open(bin_path, "rb") as f:
            code = f.read()

        # Build single-DLL import table for COREDLL.dll:
        #   [IAT] [ILT] [IMAGE_IMPORT_DESCRIPTOR (20B)] [NULL desc (20B)] [Hint/Names + DLL name]
        n = len(imports)
        iat_rva = text_rva
        ilt_rva = iat_rva + 4 * (n + 1)
        desc_rva = ilt_rva + 4 * (n + 1)
        names_rva = desc_rva + 40

        hint_blob = bytearray()
        name_rvas = []
        for sym in imports:
            name_rvas.append(names_rva + len(hint_blob))
            entry_bytes = b"\x00\x00" + sym.encode("ascii") + b"\x00"
            if len(entry_bytes) & 1:
                entry_bytes += b"\x00"
            hint_blob.extend(entry_bytes)

        dll_rva = names_rva + len(hint_blob)
        hint_blob.extend(b"COREDLL.dll\x00")

        thunks = b"".join(struct.pack("<I", rva) for rva in name_rvas) + b"\x00\x00\x00\x00"
        desc = struct.pack("<IIIII", ilt_rva, 0, 0, dll_rva, iat_rva) + b"\x00" * 20
        idata = thunks + thunks + desc + bytes(hint_blob)

        if len(idata) > impsz:
            raise ValueError(f"Import table ({len(idata)} bytes) exceeds reserved IMPSZ ({impsz})")

        body = idata + b"\x00" * (impsz - len(idata)) + code
        raw_size = (len(body) + 0x1FF) & ~0x1FF
        bss_end_rva = bss_end_va - base
        vsize = (max(len(body), bss_end_rva - text_rva) + 0xFFF) & ~0xFFF
        body += b"\x00" * (raw_size - len(body))

        entry_rva = text_rva + impsz
        size_of_headers = 0x200
        size_of_image = text_rva + vsize

        # Build DOS stub + PE32 header
        hdr = bytearray(size_of_headers)
        hdr[0:2] = b"MZ"
        struct.pack_into("<I", hdr, 0x3C, 0x80)  # e_lfanew = 0x80

        # COFF header: Machine = 0x0166 (IMAGE_FILE_MACHINE_R4000 / MIPS little-endian)
        coff = struct.pack(
            "<4sHHIIIHH",
            b"PE\x00\x00",
            0x0166,  # R4000 (MIPS32 LE, WinCE)
            1,       # NumberOfSections
            0,       # TimeDateStamp
            0,       # PointerToSymbolTable
            0,       # NumberOfSymbols
            0xE0,    # SizeOfOptionalHeader
            0x010F,  # RELOCS_STRIPPED | EXECUTABLE_IMAGE | LINE_NUMS_STRIPPED | LOCAL_SYMS_STRIPPED | 32BIT_MACHINE
        )

        # Optional header (PE32 standard + Windows fields)
        opt = struct.pack(
            "<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII",
            0x10B,          # Magic (PE32)
            8, 0,           # Linker version
            raw_size,       # SizeOfCode
            0,              # SizeOfInitializedData
            0,              # SizeOfUninitializedData
            entry_rva,      # AddressOfEntryPoint
            text_rva,       # BaseOfCode
            text_rva,       # BaseOfData
            base,           # ImageBase
            0x1000,         # SectionAlignment
            0x200,          # FileAlignment
            4, 0,           # OS version (WinCE 4.0+ accepted by CE 6)
            0, 0,           # Image version
            6, 0,           # Subsystem version (CE 6.0)
            0,              # Win32VersionValue
            size_of_image,  # SizeOfImage
            size_of_headers,# SizeOfHeaders
            0,              # CheckSum
            9,              # Subsystem (IMAGE_SUBSYSTEM_WINDOWS_CE_GUI)
            0,              # DllCharacteristics
            0x10000,        # SizeOfStackReserve
            0x1000,         # SizeOfStackCommit
            0x100000,       # SizeOfHeapReserve
            0x1000,         # SizeOfHeapCommit
            0,              # LoaderFlags
            16,             # NumberOfRvaAndSizes
        )

        dirs = [(0, 0)] * 16
        dirs[1] = (desc_rva, 40)             # Import Table
        dirs[12] = (iat_rva, 4 * (n + 1))    # IAT
        opt += b"".join(struct.pack("<II", rva, sz) for rva, sz in dirs)

        assert len(opt) == 0xE0, f"Unexpected optional header size: {len(opt)}"

        # Single RWX section containing IAT + code + data + BSS
        sec = struct.pack(
            "<8sIIIIIIHHI",
            b".text\x00\x00\x00",
            vsize,
            text_rva,
            raw_size,
            size_of_headers,
            0, 0, 0, 0,
            0xE00000E0,  # CODE | INIT_DATA | UNINIT_DATA | MEM_EXECUTE | MEM_READ | MEM_WRITE
        )

        full_hdr = coff + opt + sec
        assert 0x80 + len(full_hdr) <= size_of_headers
        hdr[0x80 : 0x80 + len(full_hdr)] = full_hdr

        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(bytes(hdr) + body)

        dis_out = subprocess.check_output(
            ["llvm-objdump-18", "-d", elf_path], text=True
        )
        gp_hits = sum(1 for ln in dis_out.splitlines() if "$gp" in ln)
        print(
            f"Built {out_path}: {len(hdr) + len(body)} bytes "
            f"(code={len(code)}B, vsize={vsize:#x}, entry_rva={entry_rva:#x}, "
            f"imports={len(imports)}, gp_refs={gp_hits})"
        )
        if gp_hits:
            raise RuntimeError(f"Found {gp_hits} $gp references in {out_path}!")


if __name__ == "__main__":
    args = sys.argv[1:]
    if len(args) < 3:
        sys.exit(f"Usage: {sys.argv[0]} OUT.EXE src.c [--src extra.c ...] [-I dir ...] [-D def ...] [-O2] IMPORT1 [IMPORT2 ...]")
    out_exe = args[0]
    srcs = [args[1]]
    incs: list[str] = []
    defs: list[str] = []
    opt = "-Os"
    imps: list[str] = []
    i = 2
    while i < len(args):
        a = args[i]
        if a == "--src" and i + 1 < len(args):
            srcs.append(args[i + 1]); i += 2
        elif a == "-I" and i + 1 < len(args):
            incs.append(args[i + 1]); i += 2
        elif a.startswith("-I") and len(a) > 2:
            incs.append(a[2:]); i += 1
        elif a == "-D" and i + 1 < len(args):
            defs.append(args[i + 1]); i += 2
        elif a.startswith("-D") and len(a) > 2:
            defs.append(a[2:]); i += 1
        elif a.startswith("-O"):
            opt = a; i += 1
        else:
            imps.append(a); i += 1
    build_pe(out_exe, srcs, imps, include_dirs=incs, defines=defs, opt_level=opt)
