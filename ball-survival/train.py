import argparse
import csv
import os
import random
from datetime import datetime

import torch
from torch import nn

from env import BallEnv, EnvConfig
from policy import Actor, Critic

LOG_COLUMNS = ["time", "it", "mean_return", "mean_eaten", "death_rate", "mean_steps",
               "policy_loss", "value_loss", "best"]


def mean(values):
    return sum(values) / max(1, len(values))


def open_log(path):
    is_new = not os.path.exists(path) or os.path.getsize(path) == 0
    if not is_new:
        with open(path, newline="") as file:
            header = next(csv.reader(file))
        if header != LOG_COLUMNS:
            raise SystemExit(f"{path} has a different header, choose another file with --log")
    file = open(path, "a", newline="")
    writer = csv.writer(file)
    if is_new:
        writer.writerow(LOG_COLUMNS)
    return file, writer


@torch.no_grad()
def rollout_episode(env, actor, critic, device):
    state = env.reset().to(device)
    states, actions, logps, rewards, values = [], [], [], [], []
    eaten = 0
    terminated = truncated = False

    while not (terminated or truncated):
        dist = actor(state)
        action = dist.sample()
        states.append(state)
        actions.append(action)
        logps.append(dist.log_prob(action).sum())
        values.append(critic(state))

        state, reward, terminated, truncated, ate = env.step(action)
        state = state.to(device)
        rewards.append(reward)
        eaten += ate

    last_value = 0.0 if terminated else float(critic(state))
    info = {
        "return": sum(rewards),
        "steps": len(rewards),
        "eaten": eaten,
        "died": float(terminated),
    }
    return states, actions, logps, rewards, values, last_value, info


def compute_gae(rewards, values, last_value, gamma=0.99, lam=0.95):
    values = [float(v) for v in values] + [last_value]
    advantages = [0.0] * len(rewards)
    gae = 0.0
    for t in reversed(range(len(rewards))):
        delta = rewards[t] + gamma * values[t + 1] - values[t]
        gae = delta + gamma * lam * gae
        advantages[t] = gae
    returns = [a + v for a, v in zip(advantages, values)]
    return advantages, returns


def collect_batch(env, actor, critic, n_rollouts, device):
    batch = {"states": [], "actions": [], "logps": [], "advantages": [], "returns": []}
    infos = []
    for _ in range(n_rollouts):
        states, actions, logps, rewards, values, last_value, info = rollout_episode(env, actor, critic, device)
        advantages, returns = compute_gae(rewards, values, last_value)
        batch["states"] += states
        batch["actions"] += actions
        batch["logps"] += logps
        batch["advantages"] += advantages
        batch["returns"] += returns
        infos.append(info)

    tensors = {key: torch.stack(batch[key]) for key in ("states", "actions", "logps")}
    for key in ("advantages", "returns"):
        tensors[key] = torch.tensor(batch[key], dtype=torch.float32, device=device)
    advantages = tensors["advantages"]
    tensors["advantages"] = (advantages - advantages.mean()) / (advantages.std(unbiased=False) + 1e-8)
    return tensors, infos


def ppo_update(actor, critic, opt_actor, opt_critic, batch, clip_eps=0.2, entropy_coef=0.01):
    dist = actor(batch["states"])
    logps = dist.log_prob(batch["actions"]).sum(dim=1)
    ratio = torch.exp(logps - batch["logps"])
    clipped = torch.clamp(ratio, 1 - clip_eps, 1 + clip_eps)
    gain = torch.min(ratio * batch["advantages"], clipped * batch["advantages"]).mean()
    entropy = dist.entropy().sum(dim=1).mean()
    policy_loss = -gain - entropy_coef * entropy
    value_loss = nn.functional.mse_loss(critic(batch["states"]), batch["returns"])

    opt_actor.zero_grad()
    opt_critic.zero_grad()
    (policy_loss + 0.5 * value_loss).backward()
    nn.utils.clip_grad_norm_(actor.parameters(), 0.5)
    nn.utils.clip_grad_norm_(critic.parameters(), 0.5)
    opt_actor.step()
    opt_critic.step()
    return policy_loss.item(), value_loss.item()


def save_checkpoint(path, actor, critic, opt_actor, opt_critic, iteration, best):
    torch.save({
        "it": iteration,
        "best": best,
        "actor": actor.state_dict(),
        "critic": critic.state_dict(),
        "opt_actor": opt_actor.state_dict(),
        "opt_critic": opt_critic.state_dict(),
    }, path)


def load_checkpoint(path, actor, critic, opt_actor, opt_critic, device):
    data = torch.load(path, map_location=device, weights_only=True)
    if "actor" not in data:
        actor.load_state_dict(data)
        return None
    actor.load_state_dict(data["actor"])
    critic.load_state_dict(data["critic"])
    if "opt_actor" not in data:
        return None
    opt_actor.load_state_dict(data["opt_actor"])
    opt_critic.load_state_dict(data["opt_critic"])
    return data["best"]


def parse_args():
    parser = argparse.ArgumentParser(description="Train the ball with PPO.")
    parser.add_argument("--iterations", type=int, default=2000)
    parser.add_argument("--rollouts", type=int, default=16)
    parser.add_argument("--epochs", type=int, default=10)
    parser.add_argument("--save-every", type=int, default=50)
    parser.add_argument("--seed", type=int, default=0)
    parser.add_argument("--resume", metavar="FILE", help="checkpoint to continue from")
    parser.add_argument("--models", default="runs", help="output folder for checkpoints")
    parser.add_argument("--log", default="runs/train_log.csv")
    parser.add_argument("--device", default="cuda" if torch.cuda.is_available() else "cpu")
    return parser.parse_args()


def main():
    args = parse_args()
    device = torch.device(args.device)
    if device.type == "cpu":
        torch.set_num_threads(1)
    print(f"torch {torch.__version__} on {device}")

    random.seed(args.seed)
    torch.manual_seed(args.seed)
    env = BallEnv(EnvConfig(device=str(device)), seed=args.seed)
    actor = Actor().to(device)
    critic = Critic().to(device)
    opt_actor = torch.optim.Adam(actor.parameters(), lr=3e-4)
    opt_critic = torch.optim.Adam(critic.parameters(), lr=1e-3)

    best = None
    if args.resume:
        best = load_checkpoint(args.resume, actor, critic, opt_actor, opt_critic, device)
        print(f"resumed from {args.resume}")

    os.makedirs(args.models, exist_ok=True)
    os.makedirs(os.path.dirname(args.log) or ".", exist_ok=True)
    log_file, log = open_log(args.log)
    with log_file:
        for it in range(1, args.iterations + 1):
            batch, infos = collect_batch(env, actor, critic, args.rollouts, device)
            stats = {key: mean([info[key] for info in infos]) for key in infos[0]}

            if best is None or stats["return"] > best:
                best = stats["return"]
                save_checkpoint(os.path.join(args.models, "best.pt"),
                                actor, critic, opt_actor, opt_critic, it, best)

            for _ in range(args.epochs):
                policy_loss, value_loss = ppo_update(actor, critic, opt_actor, opt_critic, batch)

            if it % args.save_every == 0:
                save_checkpoint(os.path.join(args.models, f"iteration_{it:05d}.pt"),
                                actor, critic, opt_actor, opt_critic, it, best)

            log.writerow([datetime.now().isoformat(timespec="seconds"), it]
                         + [round(value, 6) for value in (stats["return"], stats["eaten"], stats["died"],
                                                          stats["steps"], policy_loss, value_loss, best)])
            log_file.flush()
            print(f"it={it:4d} return={stats['return']:8.2f} eaten={stats['eaten']:5.2f} "
                  f"deaths={stats['died']:.2f} steps={stats['steps']:6.1f} best={best:8.2f}")


if __name__ == "__main__":
    main()
