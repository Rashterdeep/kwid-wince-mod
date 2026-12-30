@echo off
REM Drag and drop any video onto this .bat file to convert it for Renault Kwid MediaNav (400x240, 24fps, H.264 Baseline)
if "%~1"=="" (
    echo Drag and drop a video file onto convert_video_for_kwid.bat
    pause
    exit /b 1
)
where ffmpeg >nul 2>nul
if errorlevel 1 (
    echo ffmpeg not found! Install it first with:
    echo   winget install Gyan.FFmpeg
    pause
    exit /b 1
)
set "OUT=%~dpn1_kwid_400x240.mp4"
ffmpeg -y -i "%~1" -vf "scale=400:240:force_original_aspect_ratio=decrease,pad=400:240:(ow-iw)/2:(oh-ih)/2,format=yuv420p" -r 24 -c:v libx264 -profile:v baseline -level:v 2.1 -preset fast -tune fastdecode -coder 0 -bf 0 -refs 1 -g 48 -b:v 380k -maxrate 480k -bufsize 760k -c:a aac -ar 48000 -ac 2 -b:a 96k -movflags +faststart "%OUT%"
echo.
echo Done! Copy "%OUT%" into \MD\KWID\VIDEO\ on your FAT32 USB drive.
pause
