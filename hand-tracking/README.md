# Hand tracking

Four webcam demos built on the MediaPipe hand landmarker. Pinching the thumb and the index finger is the main gesture.

| Script | What it does |
|---|---|
| `stickman.py` | Pinch the stickman to grab it, move it, then open the fingers to drop it |
| `virtual_keyboard.py` | AZERTY keyboard: pinch a key to type, ENTER prints the text in the terminal |
| `hand_paint.py` | The left hand draws, the right hand picks the colour, the tool and the brush size |
| `hand_mouse.py` | Controls the real mouse pointer |

`hand_tracking.py` holds the shared code: detection, camera loop, gestures and drawing helpers.

## Setup

```bash
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

The MediaPipe model is stored in `models/hand_landmarker.task`.

## Usage

```bash
python stickman.py
```

Press ESC in the window to quit.

## Mouse gestures

| Gesture | Action |
|---|---|
| Move the palm | Move the pointer |
| Short thumb and index pinch | Left click |
| Long thumb and index pinch | Drag |
| Thumb and middle finger pinch | Double click |
| Thumb on the base of the little finger | Right click |
| Index and middle finger up | Scroll |

`hand_mouse.py` needs a desktop session that lets programs move the pointer. On Linux, `pyautogui` works with X11 but not with Wayland. Moving the pointer to a corner of the screen triggers the `pyautogui` fail-safe and stops the program.

## Tuning

The pinch thresholds are in pixels and depend on the distance to the camera. They are constants at the top of each script.
