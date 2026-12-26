import random
from dataclasses import dataclass

from simulation import Board


@dataclass
class EnvConfig:
    width: int = 500
    height: int = 500
    max_steps: int = 600
    speed: float = 2.0
    rot_speed: float = 3.0
    nb_spikes: int = 10
    nb_food: int = 20
    device: str = "cpu"


class BallEnv:
    def __init__(self, cfg, seed=0):
        self.cfg = cfg
        self.rng = random.Random(seed)
        self.steps = 0
        self.board = Board(
            width=cfg.width,
            height=cfg.height,
            nb_food=cfg.nb_food,
            nb_spikes=cfg.nb_spikes,
            device=cfg.device,
        )

    def reset(self):
        self.steps = 0
        return self.board.reset(seed=self.rng.randrange(2 ** 31))

    def step(self, action):
        state, reward, terminated, eaten = self.board.step(
            action,
            speed=self.cfg.speed,
            rot_speed=self.cfg.rot_speed,
        )
        self.steps += 1
        truncated = not terminated and self.steps >= self.cfg.max_steps
        return state, reward, terminated, truncated, eaten
