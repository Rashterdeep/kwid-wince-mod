@echo off
REM Build safe MN2 9.1.3 INSTALL/upgrade.lgu and UNINSTALL/downgrade.lgu on Windows
REM Place these 4 files in the SAME folder before double-clicking:
REM   1. upgrade.lgu          (your OFFICIAL Renault 9.1.3 firmware file)
REM   2. kwid-usb-pack.zip    (v11.3+ from kwid-wince-mod repo)
REM   3. lgu2dir.exe          (from https://github.com/m-a-x-s-e-e-l-i-g/LGU-file-tools)
REM   4. dir2lgu.exe          (from https://github.com/m-a-x-s-e-e-l-i-g/LGU-file-tools)

setlocal
cd /d "%~dp0"

if not exist "upgrade.lgu" (
  echo ERROR: Put your OFFICIAL 9.1.3 upgrade.lgu in this folder first!
  pause
  exit /b 1
)
if not exist "kwid-usb-pack.zip" (
  echo ERROR: Put kwid-usb-pack.zip in this folder first!
  pause
  exit /b 1
)

python build_kwid_lgu.py --official-lgu upgrade.lgu --kwid-zip kwid-usb-pack.zip --lgu2dir lgu2dir.exe --dir2lgu dir2lgu.exe --out-dir lgu_out
echo.
echo If SUCCESS, review lgu_out\DIFF_REPORT.txt BEFORE copying to USB!
pause
