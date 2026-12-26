import time

import cv2
import pyautogui

from hand_tracking import (
    INDEX_TIP, MIDDLE_TIP, THUMB_TIP, HandTracker, camera_frames, distance, show,
)

FRAME_SIZE = (800, 600)
ACTIVE_MARGIN = 100
SMOOTHING = 0.25
PINCH_THRESHOLD = 45
RIGHT_CLICK_THRESHOLD = 70
DRAG_DELAY = 0.35
DOUBLE_CLICK_COOLDOWN = 0.7
RIGHT_CLICK_COOLDOWN = 0.6
SCROLL_DEAD_ZONE = 5
SCROLL_SENSITIVITY = 0.4
PINKY_BASE = 17


def scale(value, size, target):
    ratio = (value - ACTIVE_MARGIN) / (size - 2 * ACTIVE_MARGIN)
    return min(max(ratio, 0.0), 1.0) * (target - 1)


def is_scroll_gesture(points):
    index, middle, ring, pinky = (points[tip][1] < points[tip - 2][1] for tip in (8, 12, 16, 20))
    return index and middle and not ring and not pinky


class HandMouse:
    def __init__(self):
        self.screen = pyautogui.size()
        self.position = None
        self.pinch_start = None
        self.dragging = False
        self.last_double_click = 0.0
        self.last_right_click = 0.0
        self.scroll_y = None

    def release(self):
        if self.dragging:
            pyautogui.mouseUp()
        self.dragging = False
        self.pinch_start = None
        self.scroll_y = None

    def move(self, points):
        palm = [sum(points[i][axis] for i in (0, 5, 9)) / 3 for axis in (0, 1)]
        target = [scale(palm[axis], FRAME_SIZE[axis], self.screen[axis]) for axis in (0, 1)]
        if self.position is None:
            self.position = target
        self.position = [p + (t - p) * SMOOTHING for p, t in zip(self.position, target)]
        pyautogui.moveTo(*(round(p) for p in self.position))

    def update(self, points):
        now = time.monotonic()
        thumb = points[THUMB_TIP]

        if self.scroll_y is None:
            self.move(points)

        if distance(thumb, points[INDEX_TIP]) < PINCH_THRESHOLD:
            self.scroll_y = None
            if self.pinch_start is None:
                self.pinch_start = now
            elif now - self.pinch_start > DRAG_DELAY and not self.dragging:
                pyautogui.mouseDown()
                self.dragging = True
            return "DRAG" if self.dragging else "CLICK"

        if self.pinch_start is not None:
            if not self.dragging:
                pyautogui.click()
            self.release()

        if distance(thumb, points[MIDDLE_TIP]) < PINCH_THRESHOLD:
            self.scroll_y = None
            if now - self.last_double_click > DOUBLE_CLICK_COOLDOWN:
                pyautogui.doubleClick()
                self.last_double_click = now
            return "DOUBLE CLICK"

        if is_scroll_gesture(points):
            y = points[INDEX_TIP][1]
            if self.scroll_y is None:
                self.scroll_y = y
            elif abs(y - self.scroll_y) > SCROLL_DEAD_ZONE:
                pyautogui.scroll(round((self.scroll_y - y) * SCROLL_SENSITIVITY))
                self.scroll_y = y
            return "SCROLL"
        self.scroll_y = None

        if distance(thumb, points[PINKY_BASE]) < RIGHT_CLICK_THRESHOLD:
            if now - self.last_right_click > RIGHT_CLICK_COOLDOWN:
                pyautogui.rightClick()
                self.last_right_click = now
            return "RIGHT CLICK"
        return "MOVE"


def main():
    pyautogui.PAUSE = 0
    mouse = HandMouse()
    try:
        with HandTracker() as tracker:
            for frame in camera_frames(FRAME_SIZE):
                hands = tracker.detect(frame)
                mode = "NO HAND"
                if hands:
                    points = hands[0][1]
                    mode = mouse.update(points)
                    cv2.circle(frame, points[INDEX_TIP], 10, (255, 0, 0), -1)
                    cv2.circle(frame, points[THUMB_TIP], 10, (0, 255, 255), -1)
                    cv2.circle(frame, points[MIDDLE_TIP], 10, (255, 0, 255), -1)
                else:
                    mouse.release()
                cv2.putText(frame, mode, (30, 60), cv2.FONT_HERSHEY_SIMPLEX, 1.2, (0, 255, 0), 3)
                if not show("Hand mouse", frame):
                    break
    finally:
        mouse.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
