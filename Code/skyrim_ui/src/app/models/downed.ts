export interface Downed {
  playerId: number;
  /** Time left to help them up, 0 once they're not down anymore. */
  seconds: number;
}
