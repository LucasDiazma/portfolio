import time

import cv2
import numpy as np

from hand_tracking import (
    INDEX_TIP, HandTracker, camera_frames, contains, distance, draw_hand, draw_key, draw_pinch, pinch, show,
)

FRAME_SIZE = (800, 600)
COLORS = {
    "red": (0, 0, 255),
    "blue": (255, 0, 0),
    "green": (0, 255, 0),
    "yellow": (0, 255, 255),
    "pink": (168, 116, 251),
    "purple": (128, 0, 128),
    "brown": (39, 57, 88),
    "black": (0, 0, 0),
    "white": (255, 255, 255),
    "cream": (200, 236, 254),
    "orange": (0, 165, 255),
}
ROWS = [
    ["red", "blue", "green", "yellow", "pink", "purple", "brown"],
    ["black", "white", "cream", "orange"],
    ["draw", "erase", "fill", "-", "+"],
]
KEY_WIDTH, KEY_HEIGHT, GAP = 70, 45, 8
PINCH_THRESHOLD = 25
COOLDOWN = 0.4
MAX_STROKE_JUMP = 150
MIN_RADIUS, MAX_RADIUS = 2, 60


def build_keys():
    keys = {}
    top = FRAME_SIZE[1] - len(ROWS) * (KEY_HEIGHT + GAP) - 50
    for row_index, row in enumerate(ROWS):
        y = top + row_index * (KEY_HEIGHT + GAP)
        for column, key in enumerate(row):
            x = 50 + row_index * 25 + column * (KEY_WIDTH + GAP)
            keys[key] = (x, y, x + KEY_WIDTH, y + KEY_HEIGHT)
    return keys


class Painter:
    def __init__(self):
        self.canvas = np.zeros((FRAME_SIZE[1], FRAME_SIZE[0], 3), np.uint8)
        self.keys = build_keys()
        self.color_name = "white"
        self.erasing = False
        self.radius = 8
        self.last_point = None
        self.last_press = 0.0

    def press(self, point):
        now = time.monotonic()
        if now - self.last_press <= COOLDOWN:
            return
        key = next((name for name, rect in self.keys.items() if contains(rect, point)), None)
        if key is None:
            return
        self.last_press = now
        if key in COLORS:
            self.color_name = key
        elif key == "fill":
            self.canvas[:] = COLORS[self.color_name]
        elif key == "-":
            self.radius = max(self.radius - 1, MIN_RADIUS)
        elif key == "+":
            self.radius = min(self.radius + 1, MAX_RADIUS)
        else:
            self.erasing = key == "erase"

    def stroke(self, point):
        color = (0, 0, 0) if self.erasing else COLORS[self.color_name]
        if self.last_point and distance(self.last_point, point) < MAX_STROKE_JUMP:
            cv2.line(self.canvas, self.last_point, point, color, 2 * self.radius)
        cv2.circle(self.canvas, point, self.radius, color, cv2.FILLED)
        self.last_point = point

    def update(self, hands):
        painting = False
        for label, points in hands:
            center, gap = pinch(points)
            if gap >= PINCH_THRESHOLD:
                continue
            if label == "Right":
                self.press(center)
            elif not painting:
                self.stroke(center)
                painting = True
        if not painting:
            self.last_point = None

    def render(self, hands):
        display = self.canvas.copy()
        active = {self.color_name, "erase" if self.erasing else "draw"}
        for name, rect in self.keys.items():
            draw_key(display, rect, name, active=name in active, font_scale=0.5)
        for label, points in hands:
            draw_hand(display, points)
            cv2.circle(display, points[INDEX_TIP], 8, (255, 0, 0) if label == "Right" else (255, 255, 0), cv2.FILLED)
            center, gap = pinch(points)
            if gap < PINCH_THRESHOLD:
                draw_pinch(display, center)
        status = f"Mode: {'ERASE' if self.erasing else 'DRAW'} | Color: {self.color_name} | Size: {self.radius}"
        cv2.putText(display, status, (20, FRAME_SIZE[1] - 20), cv2.FONT_HERSHEY_SIMPLEX, 0.7, (0, 255, 255), 2)
        return display


def main():
    painter = Painter()
    with HandTracker(num_hands=2) as tracker:
        for frame in camera_frames(FRAME_SIZE):
            hands = tracker.detect(frame)
            painter.update(hands)
            if not show("Hand paint", painter.render(hands)):
                break
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
