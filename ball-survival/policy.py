import torch
from torch import nn
from torch.distributions import Normal

STATE_DIM = 20
ACTION_DIM = 3


def build_mlp(input_dim, output_dim, hidden):
    return nn.Sequential(
        nn.Linear(input_dim, hidden),
        nn.ReLU(),
        nn.Linear(hidden, hidden),
        nn.ReLU(),
        nn.Linear(hidden, hidden),
        nn.ReLU(),
        nn.Linear(hidden, output_dim),
    )


class Actor(nn.Module):
    def __init__(self, state_dim=STATE_DIM, action_dim=ACTION_DIM, hidden=128):
        super().__init__()
        self.net = build_mlp(state_dim, action_dim, hidden)
        self.log_std = nn.Parameter(torch.zeros(action_dim))

    def forward(self, x):
        mean = self.net(x)
        return Normal(mean, self.log_std.exp().expand_as(mean))


class Critic(nn.Module):
    def __init__(self, state_dim=STATE_DIM, hidden=128):
        super().__init__()
        self.net = build_mlp(state_dim, 1, hidden)

    def forward(self, x):
        return self.net(x).squeeze(-1)


def load_actor(path, device="cpu"):
    data = torch.load(path, map_location=device, weights_only=True)
    actor = Actor().to(device)
    actor.load_state_dict(data["actor"] if "actor" in data else data)
    actor.eval()
    return actor
