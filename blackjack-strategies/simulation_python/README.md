# Blackjack: 7 strategies on the cardsharp simulator

Lucas Diaz and Noah Cuau.

## Files

| File | Role |
|---|---|
| `strategies.ipynb` | The seven strategies, with the basic chart computed by dynamic programming |
| `strategy_loader.py` | Loads the notebook cells tagged `export`, so the notebook stays the single source of the strategies |
| `bj_engine.py` | Adapter around cardsharp: rules, variable bets, Hi-Lo count, session loop |
| `run_tests.py` | 43 tests: rules, basic chart, strategies, house edge |
| `run_experiment.py` | Simulates the 105 configurations and saves the graph and the table |
| `results_fixed/`, `results_prop/` | Results for each bet mode |
| `docs/poster_A0.pdf` | Project poster |
| `cardsharp/` | Unmodified copy of [cardsharp 0.5.0](https://pypi.org/project/cardsharp/) by Matt Michie, MIT licence |

## Usage

Python 3.12 or later is required by cardsharp.

```bash
pip install -r requirements.txt
python run_tests.py
python run_experiment.py --mode fixed
python run_experiment.py --mode prop
```

`--quick` runs 100 sessions per configuration instead of 1,000, and `--sessions N` sets another number.

- `fixed`: the base bet is a share of the initial EUR 1,000.
- `prop`: the base bet is the same share of the current bankroll.

## Results

Mean gain after 300 hands, one player, 1,000 sessions, proportional bets:

| Strategy | 5 % | 10 % | 25 % | 50 % | 100 % |
|---|---|---|---|---|---|
| Hi-Lo counting | +19.2 % | +24.4 % | +50.3 % | -19.4 % | -50.6 % |
| Basic chart | -6.7 % | -17.7 % | -39.4 % | -32.5 % | -56.9 % |
| Beginner | -64.3 % | -87.0 % | -99.8 % | -100.0 % | -85.0 % |
| Dealer mimic | -57.2 % | -82.6 % | -94.6 % | -93.5 % | -82.8 % |
| No-bust | -59.8 % | -84.3 % | -90.7 % | -86.1 % | -84.8 % |
| Martingale | -19.4 % | -57.5 % | -29.9 % | -23.6 % | -56.9 % |
| Reverse Martingale | -11.8 % | +31.6 % | -10.0 % | -57.6 % | -56.9 % |

The means hide a very wide spread: with a 10 % stake, Hi-Lo ruins 6 players out of 10 and its average is carried by a few large wins. The error margins are in `results_summary.csv` (`final_se`).

House edge measured with flat bets, compared with reference values:

| Strategy | Measured | Reference |
|---|---|---|
| Basic chart | -0.53 % | about -0.52 % (published) |
| Dealer mimic | -5.73 % | -5.68 % (exact, infinite shoe) |
| No-bust | -6.38 % | -6.08 % (exact, infinite shoe) |
| Beginner | -7.09 % | -6.88 % (exact, infinite shoe) |

## Simulated rules

Six decks reshuffled at 75 % of the shoe. The dealer stands on soft 17 and peeks at the hole card. Blackjack pays 3:2, a push returns the bet, doubling is allowed on any two cards, one split, no surrender. Only Hi-Lo takes insurance, at a true count of +3 or more. Bets go from EUR 1 to EUR 5,000. Players at the same table share the shoe and the strategy, each with their own bankroll. A player is ruined below EUR 1.

## Problems found in cardsharp 0.5.0

They are worked around in `bj_engine.py` and in the strategies, without editing the package.

1. After a split, the original hand keeps its cached value, so 8 + 3 is scored 19. `SafePlayer` clears the cache.
2. `penetration=0.75` reshuffles after 25 % of the shoe. The adapter handles the cut card itself.
3. Doubling is limited to hard 9, 10 and 11. `TableRules` allows any two cards.
4. Every bet is 10. `VariableBets` asks the strategy.
5. Insurance crashes when the player cannot pay it. Hi-Lo checks first.

## Limits

- 1,000 sessions per configuration leave wide error margins, so the ranking of close setups is partly noise.
- The Hi-Lo bet ramp is a default choice and was not optimised.
- The basic chart assumes an infinite shoe. The only known difference with the published chart is A2 against 5, which hits instead of doubling.
