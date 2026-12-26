import cv2
import numpy as np

from hand_tracking import HandTracker, camera_frames, contains, draw_hand, draw_pinch, pinch, show

SIZE = 50
PINCH_THRESHOLD = 25
WHITE = (255, 255, 255)


def hitbox(x, y):
    return x - SIZE, y - SIZE - 30, x + SIZE, y + SIZE


def draw_stickman(image, x, y):
    neck = (x, y - SIZE // 2)
    hips = (x, y + SIZE // 2)
    cv2.circle(image, (x, y - SIZE), 25, WHITE, 2)
    cv2.line(image, neck, hips, WHITE, 3)
    for hand_x in (x - SIZE, x + SIZE):
        cv2.line(image, neck, (hand_x, y), WHITE, 3)
    for foot_x in (x - SIZE // 2, x + SIZE // 2):
        cv2.line(image, hips, (foot_x, y + SIZE), WHITE, 3)


def main():
    position = None
    grabbed = False

    with HandTracker() as tracker:
        for frame in camera_frames():
            height, width = frame.shape[:2]
            if position is None:
                position = (width // 2, height // 2)

            hands = tracker.detect(frame)
            display = np.zeros_like(frame)
            pinching = False
            for _, points in hands:
                draw_hand(display, points)
                center, gap = pinch(points)
                if gap < PINCH_THRESHOLD:
                    pinching = True
                    draw_pinch(display, center)
                    if grabbed or contains(hitbox(*position), center):
                        grabbed = True
                        position = center
            grabbed = grabbed and pinching

            x1, y1, x2, y2 = hitbox(*position)
            draw_stickman(display, *position)
            cv2.rectangle(display, (x1, y1), (x2, y2), (0, 255, 0), 2)
            if not show("Stickman", display):
                break
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
