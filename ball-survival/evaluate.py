import argparse

import torch

from env import BallEnv, EnvConfig
from policy import load_actor


@torch.inference_mode()
def evaluate(actor, episodes, seed):
    env = BallEnv(EnvConfig(), seed=seed)
    returns, eaten, deaths, steps = 0.0, 0, 0, 0
    for _ in range(episodes):
        state = env.reset()
        terminated = truncated = False
        while not (terminated or truncated):
            state, reward, terminated, truncated, ate = env.step(actor(state).mean)
            returns += reward
            eaten += ate
        deaths += terminated
        steps += env.steps
    return returns / episodes, eaten / episodes, deaths / episodes, steps / episodes


def main():
    parser = argparse.ArgumentParser(description="Evaluate saved policies without exploration noise.")
    parser.add_argument("models", nargs="+")
    parser.add_argument("--episodes", type=int, default=100)
    parser.add_argument("--seed", type=int, default=123)
    args = parser.parse_args()

    torch.set_num_threads(1)
    print(f"{'model':40s} {'return':>8s} {'eaten':>6s} {'deaths':>7s} {'steps':>6s}")
    for path in args.models:
        stats = evaluate(load_actor(path), args.episodes, args.seed)
        print(f"{path:40s} {stats[0]:8.2f} {stats[1]:6.2f} {stats[2]:7.2f} {stats[3]:6.1f}")


if __name__ == "__main__":
    main()
