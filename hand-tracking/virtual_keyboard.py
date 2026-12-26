import time

import cv2
import numpy as np

from hand_tracking import HandTracker, camera_frames, contains, draw_hand, draw_key, draw_pinch, pinch, show

ROWS = [
    list("AZERTYUIOP"),
    list("QSDFGHJKLM"),
    list("WXCVBN"),
    ["SPACE", "DEL", "ENTER"],
]
KEY_UNITS = {"SPACE": 4, "DEL": 2, "ENTER": 2}
GAP = 8
MARGIN = 10
PINCH_THRESHOLD = 25
COOLDOWN = 0.4


def build_keys(width):
    key_size = (width - 2 * MARGIN - 10 * GAP) * 2 // 21
    keys = {}
    for row_index, row in enumerate(ROWS):
        x = MARGIN + min(row_index, 1) * key_size // 2
        y = 80 + row_index * (key_size + GAP)
        for key in row:
            key_width = key_size * KEY_UNITS.get(key, 1)
            keys[key] = (x, y, x + key_width, y + key_size)
            x += key_width + GAP
    return keys


def press(key, text):
    if key == "SPACE":
        return text + " "
    if key == "DEL":
        return text[:-1]
    if key == "ENTER":
        print(text)
        return ""
    return text + key


def visible_text(text, width):
    while text and cv2.getTextSize(text, cv2.FONT_HERSHEY_SIMPLEX, 1, 2)[0][0] > width - 40:
        text = text[1:]
    return text


def main():
    keys = None
    text = ""
    last_press = 0.0
    active = None

    with HandTracker() as tracker:
        for frame in camera_frames():
            height, width = frame.shape[:2]
            keys = keys or build_keys(width)
            now = time.monotonic()
            if now - last_press > COOLDOWN:
                active = None

            hands = tracker.detect(frame)
            for _, points in hands:
                center, gap = pinch(points)
                key = next((name for name, rect in keys.items() if contains(rect, center)), None)
                if gap < PINCH_THRESHOLD and key and now - last_press > COOLDOWN:
                    text = press(key, text)
                    last_press = now
                    active = key

            display = np.zeros_like(frame)
            for name, rect in keys.items():
                draw_key(display, rect, name, active=name == active)
            for _, points in hands:
                draw_hand(display, points)
                center, gap = pinch(points)
                if gap < PINCH_THRESHOLD:
                    draw_pinch(display, center)
            cv2.putText(display, visible_text(text, width), (20, height - 20),
                        cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 255), 2)
            if not show("Virtual keyboard", display):
                break
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
