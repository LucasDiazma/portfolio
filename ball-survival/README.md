# Ball survival

Reinforcement learning project: a ball learns to eat food and avoid moving spikes with PPO, written from scratch in PyTorch.

![Viewer](docs/viewer.png)

The ball only sees through 8 food eyes and 8 spike eyes, each one returning the distance to the closest object in its cone. The state also holds the position, the angle and the energy, for 20 values in total. The three continuous actions are the horizontal speed, the vertical speed and the rotation.

An episode ends when the ball touches a spike, runs out of energy, or reaches 600 steps.

| Event | Reward |
|---|---|
| Food eaten | +10 |
| Death | -40 |
| Each step | -0.005, minus a small cost on the actions |

## Results

Mean over 200 episodes, without exploration noise:

| Model | Return | Food eaten (out of 20) | Death rate |
|---|---|---|---|
| `models/early.pt` (10 iterations) | -18.9 | 1.0 | 67 % |
| `models/best.pt` | 62.6 | 8.3 | 43 % |

## Usage

```bash
pip install -r requirements.txt
python viewer.py
python evaluate.py models/*.pt
python train.py
python train.py --resume models/best.pt
```

Training writes its checkpoints and its log to `runs/`. To watch them: `python viewer.py --models runs`.

| Viewer key | Action |
|---|---|
| Left / Right | Change model |
| Space | Pause |
| N | One step while paused |
| R | New episode |
| E / X | Show or hide the food eyes / spike eyes |
| ESC | Quit |

## Files

| File | Content |
|---|---|
| `simulation.py` | Physics, collisions, eyes and rewards |
| `env.py` | Episode logic and configuration |
| `policy.py` | Actor and critic networks |
| `train.py` | PPO training |
| `evaluate.py` | Scores saved models |
| `viewer.py` | Interactive viewer |
| `logs/train_history.csv` | History of the 24 training runs, some with a different reward |
