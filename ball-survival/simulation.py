import torch


class Board:
    def __init__(
        self,
        width,
        height,
        nb_food,
        nb_spikes,
        device="cpu",
        ball_radius=10.0,
        food_radius=10.0,
        spike_radius=10.0,
        eye_length=140.0,
        n_food_eyes=8,
        n_spike_eyes=8,
        safe_distance=60.0,
    ):
        self.width = float(width)
        self.height = float(height)
        self.nb_food = nb_food
        self.nb_spikes = nb_spikes
        self.device = torch.device(device)

        self.ball_radius = ball_radius
        self.food_radius = food_radius
        self.spike_radius = spike_radius
        self.eye_length = eye_length
        self.safe_distance = safe_distance

        self.food_eye_offsets = torch.arange(n_food_eyes, device=self.device) * (360.0 / n_food_eyes)
        self.spike_eye_offsets = 4.0 + torch.arange(n_spike_eyes, device=self.device) * (360.0 / n_spike_eyes)

        self.generator = torch.Generator(device=self.device)
        self.reset()

    def _random_positions(self, count):
        size = torch.tensor([self.width, self.height], device=self.device)
        uniform = torch.rand((count, 2), generator=self.generator, device=self.device)
        return uniform * (size - 40.0) + 20.0

    def _random_spikes(self):
        positions = self._random_positions(self.nb_spikes)
        for _ in range(100):
            too_close = torch.norm(positions - self.ball_pos, dim=1) < self.safe_distance
            if not too_close.any():
                break
            positions[too_close] = self._random_positions(int(too_close.sum()))
        return positions

    def reset(self, seed=None):
        if seed is not None:
            self.generator.manual_seed(seed)

        self.ball_pos = torch.tensor([self.width * 0.5, self.height * 0.5], device=self.device)
        self.ball_angle = torch.tensor(0.0, device=self.device)
        self.ball_energy = torch.tensor(600.0, device=self.device)
        self.ball_dead = False

        self.food_pos = self._random_positions(self.nb_food)
        self.food_alive = torch.ones(self.nb_food, dtype=torch.bool, device=self.device)

        self.spike_pos = self._random_spikes()
        directions = torch.randint(0, 2, (self.nb_spikes, 2), generator=self.generator, device=self.device)
        self.spike_vel = directions.float() * 2 - 1

        return self.observe()

    def _move_ball(self, controls, speed, rot_speed):
        limit = torch.tensor([self.width, self.height], device=self.device) - self.ball_radius
        target = self.ball_pos + controls[:2] * speed
        allowed = (target >= self.ball_radius) & (target <= limit)
        self.ball_pos = torch.where(allowed, target, self.ball_pos)
        self.ball_angle = torch.remainder(self.ball_angle + controls[2] * rot_speed, 360.0)

    def _move_spikes(self):
        limit = torch.tensor([self.width, self.height], device=self.device) - self.spike_radius
        target = self.spike_pos + self.spike_vel
        bounce = (target < self.spike_radius) | (target > limit)
        self.spike_vel = torch.where(bounce, -self.spike_vel, self.spike_vel)
        self.spike_pos = torch.minimum((self.spike_pos + self.spike_vel).clamp_min(self.spike_radius), limit)

    def _touches_ball(self, positions, radius):
        distance_sq = ((positions - self.ball_pos) ** 2).sum(dim=1)
        return distance_sq < (self.ball_radius + radius) ** 2

    def _eat_food(self):
        eaten = self._touches_ball(self.food_pos, self.food_radius) & self.food_alive
        self.food_alive = self.food_alive & ~eaten
        count = int(eaten.sum())
        self.ball_energy = self.ball_energy + 300.0 * count
        return count

    def _eye_values(self, positions, eye_offsets):
        n_eyes = eye_offsets.numel()
        if positions.shape[0] == 0:
            return torch.ones(n_eyes, device=self.device)

        relative = positions - self.ball_pos
        distance = torch.norm(relative, dim=1)
        object_angle = torch.rad2deg(torch.atan2(relative[:, 1], relative[:, 0]))
        eye_angle = self.ball_angle + eye_offsets

        gap = torch.remainder(object_angle[None, :] - eye_angle[:, None], 360.0)
        gap = torch.minimum(gap, 360.0 - gap)
        visible = (gap <= 180.0 / n_eyes) & (distance[None, :] <= self.eye_length)

        values = torch.where(visible, distance[None, :] / self.eye_length, 1.0)
        return values.min(dim=1).values

    def observe(self):
        spike_eyes = self._eye_values(self.spike_pos, self.spike_eye_offsets)
        food_eyes = self._eye_values(self.food_pos[self.food_alive], self.food_eye_offsets)
        body = torch.stack([
            self.ball_pos[0] / self.width,
            self.ball_pos[1] / self.height,
            self.ball_angle / 360.0,
            self.ball_energy / 1000.0,
        ])
        return torch.cat([body, spike_eyes, food_eyes])

    def step(self, action, speed=2.0, rot_speed=3.0):
        controls = torch.tanh(action)
        eaten = 0

        if not self.ball_dead:
            self.ball_energy = self.ball_energy - 1.0
            self._move_ball(controls, speed, rot_speed)
            self._move_spikes()
            eaten = self._eat_food()
            hit = bool(self._touches_ball(self.spike_pos, self.spike_radius).any())
            self.ball_dead = hit or float(self.ball_energy) <= 0.0

        reward = 10.0 * eaten - 0.005 - 0.001 * float((controls ** 2).sum())
        if self.ball_dead:
            reward -= 40.0
        return self.observe(), reward, self.ball_dead, eaten
