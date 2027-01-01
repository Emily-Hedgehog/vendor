@echo off
setlocal
pushd "%~dp0" || exit /b 1
python tools\clue-editor\seed.py --media
if errorlevel 1 (
  echo Cannot load game clues. Check Python 3 and opengltest\resources\clues.
  popd
  pause
  exit /b 1
)
start "" "%~dp0tools\clue-editor\index.html"
popd
exit /b 0
