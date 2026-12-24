/** Gold left behind where the player died. */
export interface Grave {
  gold: number;
  place: string;
  /** Gold picked up just now. */
  recovered: number;
}

export interface GraveDirection {
  /** Distance in metres, -1 when it's in another area. */
  distance: number;
  /** Degrees clockwise from where the player faces. */
  angle: number;
}
