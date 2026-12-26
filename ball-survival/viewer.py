import argparse
import math
import os
from pathlib import Path

import pygame
import torch

from env import BallEnv, EnvConfig
from policy import load_actor

WINDOW_SIZE = (900, 900)
FPS = 120


def list_models(folder):
    return sorted(Path(folder).glob("*.pt"))


class Viewer:
    def __init__(self, env, models, index):
        pygame.init()
        self.env = env
        self.models = models
        self.screen = pygame.display.set_mode(WINDOW_SIZE, pygame.RESIZABLE)
        self.clock = pygame.time.Clock()
        self.font = pygame.font.SysFont("consolas", 18)

        self.running = True
        self.paused = False
        self.show_eyes = True
        self.show_spike_eyes = True
        self.index = index
        self.load_model(index)

    def load_model(self, index):
        self.index = index % len(self.models)
        self.actor = load_actor(self.models[self.index])
        pygame.display.set_caption(f"Ball survival - {self.models[self.index].name}")
        self.reset()

    def reset(self):
        self.state = self.env.reset()
        self.done = False
        self.total_reward = 0.0
        self.eaten = 0

    @torch.inference_mode()
    def step(self):
        if self.done:
            return
        action = self.actor(self.state).mean
        self.state, reward, terminated, truncated, eaten = self.env.step(action)
        self.done = terminated or truncated
        self.total_reward += reward
        self.eaten += eaten

    def handle_key(self, key):
        if key == pygame.K_ESCAPE:
            self.running = False
        elif key == pygame.K_SPACE:
            self.paused = not self.paused
        elif key == pygame.K_n and self.paused:
            self.step()
        elif key == pygame.K_r:
            self.reset()
        elif key == pygame.K_e:
            self.show_eyes = not self.show_eyes
        elif key == pygame.K_x:
            self.show_spike_eyes = not self.show_spike_eyes
        elif key == pygame.K_LEFT:
            self.load_model(self.index - 1)
        elif key == pygame.K_RIGHT:
            self.load_model(self.index + 1)

    def draw_eyes(self, world, offsets, values, color_active, color_idle):
        board = self.env.board
        x, y = board.ball_pos.tolist()
        for offset, value in zip(offsets.tolist(), values.tolist()):
            angle = math.radians(float(board.ball_angle) + offset)
            end = (x + math.cos(angle) * board.eye_length, y + math.sin(angle) * board.eye_length)
            pygame.draw.line(world, color_active if value < 1.0 else color_idle, (x, y), end)

    def draw_world(self):
        board = self.env.board
        world = pygame.Surface((int(board.width), int(board.height)))
        world.fill("white")

        for x, y in board.food_pos[board.food_alive].tolist():
            pygame.draw.circle(world, "green", (x, y), board.food_radius)

        side = board.spike_radius * math.sqrt(2)
        for x, y in board.spike_pos.tolist():
            pygame.draw.rect(world, "red", pygame.Rect(x - side / 2, y - side / 2, side, side))

        if not board.ball_dead:
            n_spike_eyes = board.spike_eye_offsets.numel()
            spike_values, food_values = self.state[4:4 + n_spike_eyes], self.state[4 + n_spike_eyes:]
            if self.show_eyes:
                self.draw_eyes(world, board.food_eye_offsets, food_values, "orange", "lightgreen")
            if self.show_spike_eyes:
                self.draw_eyes(world, board.spike_eye_offsets, spike_values, "purple", "gold")
            pygame.draw.circle(world, "blue", board.ball_pos.tolist(), board.ball_radius)

        side = min(self.screen.get_size())
        self.screen.blit(pygame.transform.smoothscale(world, (side, side)), (0, 0))

    def draw_overlay(self):
        board = self.env.board
        status = "dead" if board.ball_dead else "finished" if self.done else "paused" if self.paused else "running"
        lines = [
            f"model: {self.models[self.index].name} ({self.index + 1}/{len(self.models)})   {status}",
            f"steps: {self.env.steps}   return: {self.total_reward:.2f}   eaten: {self.eaten}   "
            f"energy: {float(board.ball_energy):.0f}",
            "LEFT/RIGHT model | R reset | SPACE pause | N step",
            "E food eyes | X spike eyes | ESC quit",
        ]
        for i, line in enumerate(lines):
            self.screen.blit(self.font.render(line, True, "black"), (8, 8 + 20 * i))

    def run(self):
        while self.running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    self.running = False
                elif event.type == pygame.KEYDOWN:
                    self.handle_key(event.key)
            if not self.paused:
                self.step()

            self.screen.fill("white")
            self.draw_world()
            self.draw_overlay()
            pygame.display.flip()
            self.clock.tick(FPS)
        pygame.quit()


def main():
    parser = argparse.ArgumentParser(description="Watch a trained policy play.")
    parser.add_argument("--models", default="models", help="folder with .pt files")
    parser.add_argument("--start", default="best.pt", help="file shown first")
    parser.add_argument("--max-steps", type=int, default=5000)
    parser.add_argument("--seed", type=int, default=0)
    args = parser.parse_args()

    models = list_models(args.models)
    if not models:
        raise SystemExit(f"No model found in {os.path.abspath(args.models)}")
    names = [path.name for path in models]
    index = names.index(args.start) if args.start in names else 0

    torch.set_num_threads(1)
    env = BallEnv(EnvConfig(max_steps=args.max_steps), seed=args.seed)
    Viewer(env, models, index).run()


if __name__ == "__main__":
    main()
