import { ChangeDetectionStrategy, Component, Input } from '@angular/core';

type Point = [number, number];

// A warrior on one knee, both hands on the sword. And the same one standing, sword up.
const STARS: { down: Point; up: Point }[] = [
  { down: [14, 93], up: [34, 96] }, // Back foot
  { down: [36, 94], up: [40, 77] },
  { down: [64, 95], up: [66, 96] }, // Front foot
  { down: [62, 74], up: [60, 77] },
  { down: [36, 72], up: [44, 57] }, // Hips
  { down: [46, 73], up: [56, 57] },
  { down: [40, 51], up: [37, 35] }, // Shoulders
  { down: [57, 50], up: [63, 35] },
  { down: [50, 64], up: [28, 46] },
  { down: [70, 57], up: [32, 59] }, // Left hand
  { down: [66, 66], up: [75, 30] },
  { down: [73, 53], up: [78, 15] }, // Right hand
  { down: [75, 96], up: [92, -9] }, // Tip of the sword
  { down: [55, 41], up: [50, 25] }, // Head
  { down: [46, 29], up: [39, 10] }, // Horns of the helmet
  { down: [65, 30], up: [61, 10] },
];

// From the ground up
const LINES: Point[] = [
  [0, 1],
  [2, 3],
  [1, 4],
  [3, 5],
  [4, 5],
  [4, 6],
  [5, 7],
  [6, 8],
  [8, 9],
  [7, 10],
  [10, 11],
  [11, 12],
  [6, 13],
  [7, 13],
  [13, 14],
  [13, 15],
];

/** Somebody who is down, as a constellation: its stars go out as time passes, and it stands up along with them. */
@Component({
  selector: 'app-fallen-star',
  templateUrl: './fallen-star.component.html',
  styleUrls: ['./fallen-star.component.scss'],
  changeDetection: ChangeDetectionStrategy.OnPush,
  standalone: false,
  host: { '[class.together]': 'isTogether' },
})
export class FallenStarComponent {
  /** How much of their time is left, from 0 to 1. */
  @Input() public life = 1;
  /** How far they have been helped up, from 0 to 1. */
  @Input() public help = 0;
  /** Both hold on to each other. */
  @Input() public isTogether = false;

  public readonly stars = STARS;
  public readonly lines = LINES;

  public at(star: number): Point {
    const { down, up } = STARS[star];
    return [0, 1].map(i => down[i] + (up[i] - down[i]) * this.help) as Point;
  }

  /** They go out from the ground up, the helmet is the last one. */
  public isLit(star: number): boolean {
    const reached = LINES.findIndex(line => line.includes(star));
    return (
      this.help * LINES.length > reached + 0.5 ||
      this.life * STARS.length > STARS.length - 1 - star
    );
  }

  public drawn(line: number): number {
    return Math.min(1, Math.max(0, this.help * LINES.length - line));
  }

  public path(line: number): string {
    const [from, to] = LINES[line].map(star => this.at(star));
    return `M${from}L${to}`;
  }

  public place(star: number): string {
    const [x, y] = this.at(star);
    return `translate(${x}px, ${y}px)`;
  }
}
