import math
import time
from pathlib import Path

import cv2
import mediapipe as mp
from mediapipe.tasks import python
from mediapipe.tasks.python import vision

MODEL_PATH = Path(__file__).parent / "models" / "hand_landmarker.task"

THUMB_TIP = 4
INDEX_TIP = 8
MIDDLE_TIP = 12
ESCAPE_KEY = 27

HAND_CONNECTIONS = [
    (0, 1), (1, 2), (2, 3), (3, 4),
    (0, 5), (5, 6), (6, 7), (7, 8),
    (5, 9), (9, 10), (10, 11), (11, 12),
    (9, 13), (13, 14), (14, 15), (15, 16),
    (13, 17), (0, 17), (17, 18), (18, 19), (19, 20),
]


class HandTracker:
    def __init__(self, num_hands=1):
        options = vision.HandLandmarkerOptions(
            base_options=python.BaseOptions(model_asset_path=str(MODEL_PATH)),
            running_mode=vision.RunningMode.VIDEO,
            num_hands=num_hands,
        )
        self.landmarker = vision.HandLandmarker.create_from_options(options)
        self.start = time.monotonic()
        self.last_timestamp = -1

    def __enter__(self):
        return self

    def __exit__(self, *exc_info):
        self.landmarker.close()

    def detect(self, frame):
        height, width = frame.shape[:2]
        rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        image = mp.Image(image_format=mp.ImageFormat.SRGB, data=rgb)
        timestamp = max(int((time.monotonic() - self.start) * 1000), self.last_timestamp + 1)
        self.last_timestamp = timestamp
        result = self.landmarker.detect_for_video(image, timestamp)
        return [
            (handedness[0].category_name, [(int(p.x * width), int(p.y * height)) for p in landmarks])
            for handedness, landmarks in zip(result.handedness, result.hand_landmarks)
        ]


def camera_frames(size=None, index=0):
    capture = cv2.VideoCapture(index)
    if not capture.isOpened():
        raise SystemExit(f"Camera {index} is not available")
    try:
        while True:
            ok, frame = capture.read()
            if not ok:
                break
            frame = cv2.flip(frame, 1)
            yield cv2.resize(frame, size) if size else frame
    finally:
        capture.release()


def show(title, image):
    cv2.imshow(title, image)
    return cv2.waitKey(1) != ESCAPE_KEY


def distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def pinch(points):
    thumb, index = points[THUMB_TIP], points[INDEX_TIP]
    center = ((thumb[0] + index[0]) // 2, (thumb[1] + index[1]) // 2)
    return center, distance(thumb, index)


def contains(rect, point):
    x1, y1, x2, y2 = rect
    return x1 <= point[0] <= x2 and y1 <= point[1] <= y2


def draw_hand(image, points):
    for start, end in HAND_CONNECTIONS:
        cv2.line(image, points[start], points[end], (255, 0, 0), 2)
    for point in points:
        cv2.circle(image, point, 4, (0, 255, 0), -1)


def draw_pinch(image, center):
    cv2.circle(image, center, 10, (0, 255, 255), -1)


def draw_key(image, rect, label, active=False, font_scale=0.6):
    x1, y1, x2, y2 = rect
    cv2.rectangle(image, (x1, y1), (x2, y2), (0, 0, 0), -1)
    cv2.rectangle(image, (x1, y1), (x2, y2), (0, 255, 0) if active else (255, 255, 255), 2)
    (text_width, text_height), _ = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, font_scale, 1)
    origin = ((x1 + x2 - text_width) // 2, (y1 + y2 + text_height) // 2)
    cv2.putText(image, label, origin, cv2.FONT_HERSHEY_SIMPLEX, font_scale, (255, 255, 255), 1, cv2.LINE_AA)
