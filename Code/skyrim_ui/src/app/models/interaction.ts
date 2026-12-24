/** What players can tell each other, in the order of the game's InteractionKind. */
export enum Interaction {
  ASK_TRADE,
  ASK_GAME,
  ACCEPT,
  DECLINE,
  /** Rock, paper or scissors, as an index of MOVES. */
  MOVE,
  /** What both rolled: the sender's times 100, plus the receiver's. */
  DICE,
  /** An index of GESTURES. */
  GESTURE,
  /** The game offers to catch up with a friend who is further in the story. */
  ASK_STORY,
}

export type Question =
  Interaction.ASK_TRADE | Interaction.ASK_GAME | Interaction.ASK_STORY;

/** Each one beats the one before it. */
export const MOVES = ['ROCK', 'PAPER', 'SCISSORS'] as const;

/** In the order of cGestures in CoopService. */
export const GESTURES = [
  'WAVE',
  'BOW',
  'SALUTE',
  'APPLAUD',
  'LAUGH',
  'DRINK',
  'COME',
  'DANCE',
] as const;

/** What players do on their own, right after GESTURES in CoopService. */
export const REACTIONS = [
  'GIVE',
  'SURRENDER',
  'LAUGH',
  'HELP',
  ...MOVES,
] as const;

/** Above 0 when the first move wins, below when the second does. */
export function compareMoves(a: number, b: number): number {
  return a === b ? 0 : (a - b + 3) % 3 === 1 ? 1 : -1;
}
