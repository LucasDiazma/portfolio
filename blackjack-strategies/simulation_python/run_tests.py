import argparse
import math
import os
import sys
from multiprocessing import Pool

import bj_engine as E
from cardsharp.blackjack.hand import BlackjackHand
from cardsharp.common.card import Card, Rank, Suit
from strategy_loader import NS

RANK = {1: Rank.ACE, 2: Rank.TWO, 3: Rank.THREE, 4: Rank.FOUR, 5: Rank.FIVE, 6: Rank.SIX, 7: Rank.SEVEN,
        8: Rank.EIGHT, 9: Rank.NINE, 10: Rank.TEN}
A = E.Action


def cards(vals):
    return [Card(Suit.HEARTS, RANK[v]) for v in vals]


def scripted_round(deal, actions, insurance=False, bet=100.0):
    class Script(NS['BJStrategy']):
        def __init__(self):
            self.acts = list(actions)

        def place_bet(self, player, game):
            return bet

        def decide_action(self, player, dealer_up_card, game=None):
            return self.acts.pop(0) if self.acts else A.STAND

        def decide_insurance(self, player):
            return insurance

    rules, io = E.make_rules(), E.DummyIOInterface()
    shoe = E.Shoe(num_decks=6, penetration=0.25)
    shoe.cards = cards(deal) + shoe.cards[:60]
    shoe.next_card_index = 0
    shoe.reshuffle_point = shoe.total_cards
    game = E.BlackjackGame(rules, io, shoe)
    game.table = E.TableState(shoe)
    p = E.SafePlayer('P', io, Script(), initial_money=1000.0)
    p.game = game
    game.players = [p]
    game.set_state(E.VariableBets())
    game.play_round()
    return p.money - 1000.0


class FakePlayer:
    def __init__(self, vals, bet=100.0):
        self.current_hand = BlackjackHand()
        for c in cards(vals):
            self.current_hand.add_card(c)
        self.hands = [self.current_hand]
        self.bets = [bet]
        self.current_hand_index = 0

    def can_afford(self, amount):
        return True


def chart_action(vals, up):
    strat = NS['BasicChart']()
    return strat.basic_action(FakePlayer(vals), up)


def run_unit_tests():
    out = []

    def check(name, got, want):
        ok = (abs(got - want) < 1e-9) if isinstance(want, float) else (got == want)
        out.append((name, ok, f'got {got}, expected {want}'))

    check('blackjack pays 3:2', scripted_round([1, 9, 10, 7, 10], []), 150.0)
    check('blackjack vs blackjack is a push', scripted_round([1, 1, 10, 10], []), 0.0)
    check('dealer blackjack beats 20 (dealer peeks)', scripted_round([10, 10, 10, 1], []), -100.0)
    check('20 beats 19', scripted_round([10, 10, 10, 9], []), 100.0)
    check('equal totals return the bet', scripted_round([10, 10, 8, 8], []), 0.0)
    check('dealer stands on soft 17', scripted_round([10, 1, 8, 6], []), 100.0)
    check('dealer draws to 17 and busts', scripted_round([10, 10, 5, 6, 10], [A.STAND]), 100.0)
    check('double down wins twice the bet', scripted_round([5, 6, 6, 10, 10, 10], [A.DOUBLE]), 200.0)
    check('double down loses twice the bet', scripted_round([5, 10, 6, 9, 2], [A.DOUBLE]), -200.0)
    check('split: both hands scored from their own cards (8+3, hit 9 = 20)',
          scripted_round([8, 6, 8, 10, 3, 10, 9, 10], [A.SPLIT, A.HIT, A.STAND, A.STAND]), 200.0)
    check('split: original hand is scored 8+3 = 11, not 19 (cardsharp bug fixed by SafePlayer)',
          scripted_round([8, 10, 8, 9, 3, 10, 8], [A.SPLIT, A.HIT, A.STAND, A.STAND]), -100.0)
    check('split aces: one card each, 21 pays 1:1 not 3:2',
          scripted_round([1, 9, 1, 7, 10, 10, 10], [A.SPLIT]), 200.0)
    check('insurance wins 2:1 against a dealer blackjack',
          scripted_round([10, 1, 9, 10], [], insurance=True), 0.0)
    check('insurance is lost without a dealer blackjack',
          scripted_round([10, 1, 9, 6], [], insurance=True), 50.0)

    check('chart: hard 16 vs 10 hits', chart_action([10, 6], 10), A.HIT)
    check('chart: hard 12 vs 4 stands', chart_action([10, 2], 4), A.STAND)
    check('chart: hard 11 vs 6 doubles', chart_action([5, 6], 6), A.DOUBLE)
    check('chart: hard 10 vs 10 hits', chart_action([4, 6], 10), A.HIT)
    check('chart: soft 18 vs 9 hits', chart_action([1, 7], 9), A.HIT)
    check('chart: soft 18 vs 6 doubles', chart_action([1, 7], 6), A.DOUBLE)
    check('chart: soft 19 stands vs 6 (S17)', chart_action([1, 8], 6), A.STAND)
    check('chart: 8,8 vs 10 splits', chart_action([8, 8], 10), A.SPLIT)
    check('chart: 10,10 vs 6 stands', chart_action([10, 10], 6), A.STAND)
    check('chart: A,A vs 6 splits', chart_action([1, 1], 6), A.SPLIT)
    check('chart: 9,9 vs 7 stands', chart_action([9, 9], 7), A.STAND)

    check('no-bust: hard 11 hits', NS['NoBust']().decide_action(FakePlayer([5, 6]), cards([10])[0]), A.HIT)
    check('no-bust: hard 12 stands', NS['NoBust']().decide_action(FakePlayer([10, 2]), cards([10])[0]), A.STAND)
    check('no-bust: soft 17 hits', NS['NoBust']().decide_action(FakePlayer([1, 6]), cards([10])[0]), A.HIT)
    check('no-bust: soft 18 stands', NS['NoBust']().decide_action(FakePlayer([1, 7]), cards([10])[0]), A.STAND)
    check('dealer mimic: 16 hits, 17 stands',
          (NS['DealerMimic']().decide_action(FakePlayer([10, 6]), None),
           NS['DealerMimic']().decide_action(FakePlayer([10, 7]), None)), (A.HIT, A.STAND))
    check('beginner: 11 hits, 17 stands',
          (NS['Beginner']().decide_action(FakePlayer([5, 6]), None),
           NS['Beginner']().decide_action(FakePlayer([10, 7]), None)), (A.HIT, A.STAND))

    check('Hi-Lo card values (2-6 +1, 7-9 0, 10/A -1)',
          [E.hilo(c) for c in cards([2, 6, 7, 9, 10, 1])], [1, 1, 0, 0, -1, -1])

    class G:
        pass

    shoe = E.Shoe(num_decks=6, penetration=0.25)
    game = G()
    game.table = E.TableState(shoe)
    player = E.SafePlayer('P', E.DummyIOInterface(), None, initial_money=1000.0)
    bets = []
    hl = NS['HiLo']()
    hl.stake, hl.mode = 0.05, 0
    for tc in (-3, 0, 1, 2, 3, 4, 5, 9):
        game.table.rc = 6 * tc
        bets.append(hl.place_bet(player, game))
    check('Hi-Lo bets 50 x ramp [1,1,1,2,4,6,8,8] as the true count goes -3,0,1,2,3,4,5,9',
          bets, [50.0, 50.0, 50.0, 100.0, 200.0, 300.0, 400.0, 400.0])
    player.bets = [100.0]
    game.table.rc = 18
    game.dealer = type('D', (), {'current_hand': BlackjackHand()})()
    game.visible_cards = []
    player.game = game
    check('Hi-Lo takes insurance at true count +3 only',
          (hl.decide_insurance(player), (setattr(game.table, 'rc', 12), hl.decide_insurance(player))[1]),
          (True, False))
    game.table.rc = 18
    player.money = 10.0
    check('Hi-Lo does not ask for insurance it cannot pay', hl.decide_insurance(player), False)
    player.money = 1000.0

    for cls, results, want in (
            ('Martingale', [-1, -1, 1, 0, -1], [50.0, 100.0, 200.0, 50.0, 50.0, 100.0]),
            ('ReverseMartingale', [1, 1, -1, 0, 1], [50.0, 100.0, 200.0, 50.0, 50.0, 100.0])):
        st = NS[cls]()
        st.stake, st.mode = 0.05, 0
        seq = [st.place_bet(player, game)]
        for r in results:
            st.after_round(player, r)
            seq.append(st.place_bet(player, game))
        check(f'{cls} bet sequence {results}', seq, want)
    st = NS['Martingale']()
    st.stake, st.mode, st.streak = 0.05, 0, 20
    check('bet is capped by the bankroll', st.place_bet(player, game), 1000.0)
    player.money = 1e9
    check('bet is capped at EUR 5,000', st.place_bet(player, game), 5000.0)
    return out


def edge(args):
    name, hands, seed = args
    cls = NS['STRATEGIES'][name]
    r = E.run_session(cls, 0.001, 0, 1, rounds=hands, checkpoint=hands, seed=seed, init_bank=1e9)
    return name, 100.0 * r['net'][0] / r['wag'][0], r['hands'][0]


EXACT = {'Beginner': -6.876, 'Dealer mimic': -5.675, 'No-bust': -6.079}


def run_stat_tests(workers):
    plan = [('Basic chart (fixed bet)', 600000, 11), ('Beginner', 200000, 12),
            ('Dealer mimic', 200000, 13), ('No-bust', 200000, 14)]
    with Pool(workers) as pool:
        res = pool.map(edge, plan)
    out = []
    for name, e, h in res:
        tol = 3.5 * 115.0 / math.sqrt(h) + 0.1
        want, source = (EXACT[name], 'exact infinite shoe') if name in EXACT else (-0.52, 'published about')
        out.append((f'house edge, {name}, flat bets, {h:,} hands', abs(e - want) <= tol,
                    f'measured {e:+.2f} %, {source} {want:+.2f} % (tolerance {tol:.2f})'))
    return out


def main():
    parser = argparse.ArgumentParser(description='Check the rules, the strategies and the house edge.')
    parser.add_argument('--skip-stat-tests', action='store_true', help='skip the long house-edge tests')
    parser.add_argument('--workers', type=int, default=os.cpu_count() or 2)
    args = parser.parse_args()

    results = run_unit_tests()
    if not args.skip_stat_tests:
        results += run_stat_tests(args.workers)
    failed = [(name, detail) for name, ok, detail in results if not ok]
    for name, detail in failed:
        print(f'FAIL  {name}  ({detail})')
    print(f'{len(results) - len(failed)}/{len(results)} tests passed')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
