import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from cardsharp.blackjack.actor import Player
from cardsharp.blackjack.action import Action
from cardsharp.blackjack.blackjack import BlackjackGame
from cardsharp.blackjack.rules import Rules
from cardsharp.blackjack.state import PlacingBetsState, DealingState
from cardsharp.common.io_interface import DummyIOInterface
from cardsharp.common.shoe import Shoe

__all__ = ['Action', 'TableRules', 'make_rules', 'run_session', 'TableState', 'hilo']

BANK = 1000.0
MIN_BET = 1.0
MAX_BET = 5000.0
DECKS = 6
CUT_CARD = int(DECKS * 52 * 0.75)


class TableRules(Rules):
    def can_double_down(self, hand):
        return self.allow_double_down and len(hand.cards) == 2


def make_rules():
    return TableRules(
        blackjack_payout=1.5, dealer_hit_soft_17=False, allow_split=True, allow_double_down=True,
        allow_insurance=True, allow_surrender=False, num_decks=DECKS, min_bet=MIN_BET,
        max_bet=2 * MAX_BET,
        allow_double_after_split=True, allow_resplitting=False, dealer_peek=True, max_splits=1)


def hilo(card):
    v = card.rank.rank_value
    if 2 <= v <= 6:
        return 1
    if v >= 10:
        return -1
    return 0


class TableState:
    def __init__(self, shoe):
        self.shoe = shoe
        self.rc = 0

    def live_count(self, game):
        hole = game.dealer.current_hand.cards[1] if len(game.dealer.current_hand.cards) >= 2 else None
        c = self.rc
        for card in game.visible_cards:
            if card is not hole:
                c += hilo(card)
        return c

    def true_count(self, game=None):
        left = (self.shoe.total_cards - self.shoe.next_card_index) / 52.0
        left = max(left, 0.25)
        rc = self.live_count(game) if game is not None else self.rc
        return math.floor(rc / left)


class SafePlayer(Player):
    def split(self):
        super().split()
        hand = self.hands[self.current_hand_index]
        hand._cache.update(value=None, non_ace_value=None, num_aces=None, is_soft=None, is_blackjack=None)


class VariableBets(PlacingBetsState):
    def handle(self, game):
        for p in game.players:
            amount = p.strategy.place_bet(p, game)
            p.place_bet(amount, game.rules.min_bet)
        game.set_state(DealingState())


def run_session(make_strategy, stake, mode, n_seats, rounds=300, checkpoint=5, seed=1, init_bank=BANK):
    random.seed(seed)
    rules = make_rules()
    io = DummyIOInterface()
    shoe = Shoe(num_decks=DECKS, penetration=0.25)
    shoe.reshuffle_point = shoe.total_cards
    game = BlackjackGame(rules, io, shoe)
    game.table = TableState(shoe)
    players = []
    for i in range(n_seats):
        strat = make_strategy()
        strat.stake, strat.mode = stake, mode
        p = SafePlayer(f"P{i + 1}", io, strat, initial_money=init_bank)
        p.game = game
        game.players.append(p)
        players.append(p)
    n_cp = rounds // checkpoint + 1
    rec = [[init_bank] * n_cp for _ in range(n_seats)]
    wag = [0.0] * n_seats
    hands = [0] * n_seats
    ruin = [-1] * n_seats
    for rnd in range(1, rounds + 1):
        if shoe.next_card_index >= CUT_CARD:
            shoe.shuffle()
            game.table.rc = 0
        game.players = [p for p in players if p.money >= MIN_BET]
        if game.players:
            before = {p: p.money for p in game.players}
            start = shoe.next_card_index
            game.set_state(VariableBets())
            game.play_round()
            for p in game.players:
                i = players.index(p)
                wag[i] += p.total_bets
                hands[i] += 1
                p.strategy.after_round(p, p.money - before[p])
                if p.money < MIN_BET:
                    ruin[i] = rnd
            game.table.rc += sum(hilo(c) for c in shoe.cards[start:shoe.next_card_index])
            game.reset()
        if rnd % checkpoint == 0:
            for i, p in enumerate(players):
                rec[i][rnd // checkpoint] = p.money
    net = [p.money - init_bank for p in players]
    return dict(rec=rec, wag=wag, net=net, hands=hands, ruin=ruin)
