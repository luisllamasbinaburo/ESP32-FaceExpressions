# Simulator

Runs the real FaceExpressions library on a PC.

- `main.cpp` writes the frames of the README images (`make_images.ps1` builds, tests and encodes them with ImageMagick).
- `preview_win.cpp` is a live Windows window: arrows change expression, Space blinks, T changes theme, A toggles the tour, drag the mouse to move the gaze, L to look around again.
- `Sim.h` holds the RGB565 frame, the PPM writer and the M5StickC Plus drawn around the screen.

```powershell
powershell -ExecutionPolicy Bypass -File tools/simulator/make_images.ps1
.\build\tools\simulator\Release\faceexpressions_preview.exe
```
