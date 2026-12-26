import argparse
import math
import os
from multiprocessing import Pool

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.lines import Line2D

import bj_engine as E
from strategy_loader import NS

HERE = os.path.dirname(os.path.abspath(__file__))
ROUNDS, CHECKPOINT, BANK = 300, 5, E.BANK
BASE_SEED = 20261214
HUES = ['#1a9850', '#111111', '#d7191c', '#1f5fd6', '#e0449a', '#e09b00', '#6a3d9a']


def run_config(task):
    name, stake, n_seats, mode, sessions = task
    cls = NS['STRATEGIES'][name]
    n_cp = ROUNDS // CHECKPOINT + 1
    rec = np.zeros((sessions, n_cp))
    final = np.zeros(sessions)
    wag = net = hands = ruined = 0.0
    n_seat_total = 0
    for s in range(sessions):
        r = E.run_session(cls, stake, mode, n_seats, rounds=ROUNDS, checkpoint=CHECKPOINT, seed=BASE_SEED + s)
        a = np.array(r['rec'])
        rec[s] = a.mean(axis=0)
        final[s] = a[:, -1].mean()
        wag += sum(r['wag'])
        net += sum(r['net'])
        hands += sum(r['hands'])
        ruined += sum(1 for x in r['ruin'] if x >= 0)
        n_seat_total += n_seats
    return dict(strategy=name, stake=stake, players=n_seats, sessions=sessions,
                final_mean=final.mean(), final_median=float(np.median(final)),
                final_se=final.std(ddof=1) / math.sqrt(sessions),
                total_gain_pct=(final.mean() / BANK - 1) * 100,
                ev_per_hand_eur=net / hands if hands else 0.0,
                ret_per_eur_wagered_pct=100 * net / wag if wag else 0.0,
                ruin_rate_pct=100 * ruined / n_seat_total,
                p_profit_pct=100 * float((final > BANK).mean()),
                curve=rec.mean(axis=0))


def run_grid(mode, sessions, workers, out_dir):
    tasks = [(name, st, ns_, mode, sessions) for name in NS['STRATEGIES'] for st in NS['STAKES'] for ns_ in NS['TABLES']]
    tasks.sort(key=lambda t: -t[2])
    rows = []
    with Pool(workers) as pool:
        for r in pool.imap_unordered(run_config, tasks):
            rows.append(r)
    order = {n: i for i, n in enumerate(NS['STRATEGIES'])}
    rows.sort(key=lambda r: (order[r['strategy']], r['players'], r['stake']))
    curves = {'x': np.arange(0, ROUNDS + 1, CHECKPOINT)}
    for r in rows:
        curves[f"{r['strategy']}|{r['stake']}|{r['players']}"] = r.pop('curve')
    df = pd.DataFrame(rows)
    df.to_csv(os.path.join(out_dir, 'results_summary.csv'), index=False)
    return df, curves


def plot_all(curves, df, strategies, mode):
    plt.rcParams.update({'font.size': 9, 'axes.spines.top': False, 'axes.spines.right': False,
                         'legend.frameon': False, 'axes.titlelocation': 'left', 'savefig.dpi': 200,
                         'savefig.bbox': 'tight', 'font.family': 'DejaVu Sans'})
    x = curves['x']
    fig, ax = plt.subplots(figsize=(10.0, 5.0))
    ax.axhline(BANK, color='#6B6B6B', lw=0.8, ls=(0, (4, 3)), zorder=0)
    handles, labels = [], []
    ymin = ymax = BANK
    for i, st in enumerate(strategies):
        d = df[df.strategy == st]
        best, worst = d.loc[d.final_mean.idxmax()], d.loc[d.final_mean.idxmin()]
        for r, kind, ls in ((best, 'best', '-'), (worst, 'worst', (0, (1, 1.6)))):
            y = curves[f'{st}|{r.stake}|{int(r.players)}']
            ymin, ymax = min(ymin, y.min()), max(ymax, y.max())
            ax.plot(x, y, color=HUES[i], ls=ls, lw=2.2)
            stake = f'{r.stake * 100:g} %' if mode == 0 else f'{r.stake * 100:g} % of bankroll'
            handles.append(Line2D([0], [0], color=HUES[i], lw=2.2, ls=ls))
            labels.append(f'{st}: {kind} ({stake}, {int(r.players)} player{"s" if r.players > 1 else ""})')
    ax.set_xlim(0, x[-1])
    pad = 0.05 * (ymax - ymin)
    ax.set_ylim(max(0, ymin - pad), ymax + pad)
    ax.set_xlabel('Hands played')
    ax.set_ylabel('Mean bankroll (€)')
    ax.set_title(f'Best (solid) and worst (dotted) setup of each strategy: mean bankroll over {int(x[-1])} hands, from €1,000')
    handles.append(Line2D([0], [0], color='#6B6B6B', lw=0.9, ls=(0, (4, 3))))
    labels.append('starting €1,000')
    ax.legend(handles, labels, title='Strategy (solid = best setup, dotted = worst setup)', loc='upper left',
              bbox_to_anchor=(1.01, 1.0), alignment='left', fontsize=8, labelspacing=0.55)
    return fig


def save_graph(df, curves, mode, out_dir):
    strategies = list(dict.fromkeys(df.strategy))
    fig = plot_all(curves, df, strategies, mode)
    fig.savefig(os.path.join(out_dir, 'all_strategies_best_worst.png'))
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description='Simulate the 105 configurations and save the graph and the table.')
    parser.add_argument('--mode', choices=['fixed', 'prop'], default='fixed',
                        help='fixed: stake x EUR 1,000; prop: stake x current bankroll')
    parser.add_argument('--sessions', type=int, default=1000, help='simulated sessions per configuration')
    parser.add_argument('--quick', action='store_true', help='100 sessions per configuration')
    parser.add_argument('--workers', type=int, default=os.cpu_count() or 2)
    parser.add_argument('--out', default=None, help='output folder (default: results_<mode>)')
    args = parser.parse_args()

    mode = 0 if args.mode == 'fixed' else 1
    sessions = 100 if args.quick else args.sessions
    out_dir = os.path.join(HERE, args.out or f'results_{args.mode}')
    os.makedirs(out_dir, exist_ok=True)

    df, curves = run_grid(mode, sessions, args.workers, out_dir)
    save_graph(df, curves, mode, out_dir)
    print(f'{len(df)} configurations saved to {out_dir}')


if __name__ == '__main__':
    main()
