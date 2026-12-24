import { ChangeDetectionStrategy, Component, Input } from '@angular/core';

interface Shape {
  stars: [number, number][];
  /** Drawn in this order, as indices of the stars. */
  lines: [number, number][];
}

const SHAPES: Record<string, Shape> = {
  // A boulder
  ROCK: {
    stars: [
      [14, 62],
      [25, 34],
      [48, 18],
      [75, 27],
      [88, 56],
      [71, 81],
      [33, 83],
      [47, 50],
    ],
    lines: [
      [0, 1],
      [1, 2],
      [2, 3],
      [3, 4],
      [4, 5],
      [5, 6],
      [6, 0],
      [7, 1],
      [7, 3],
      [7, 5],
      [7, 6],
    ],
  },
  // A scroll, rolled up at both ends
  PAPER: {
    stars: [
      [22, 27],
      [32, 13],
      [80, 13],
      [88, 24],
      [72, 27],
      [72, 73],
      [80, 87],
      [30, 87],
      [16, 87],
      [12, 75],
      [32, 73],
    ],
    lines: [
      [4, 0],
      [0, 1],
      [1, 2],
      [2, 3],
      [3, 4],
      [4, 5],
      [5, 6],
      [6, 7],
      [7, 8],
      [8, 9],
      [9, 10],
      [10, 5],
      [0, 10],
    ],
  },
  // Open shears
  SCISSORS: {
    stars: [
      [27, 9],
      [73, 9],
      [50, 50],
      [36, 66],
      [17, 71],
      [19, 90],
      [36, 88],
      [64, 66],
      [83, 71],
      [81, 90],
      [64, 88],
    ],
    lines: [
      [0, 2],
      [2, 7],
      [7, 8],
      [8, 9],
      [9, 10],
      [10, 7],
      [1, 2],
      [2, 3],
      [3, 4],
      [4, 5],
      [5, 6],
      [6, 3],
    ],
  },
  // A die with twenty sides
  DIE: {
    stars: [
      [50, 5],
      [89, 27],
      [89, 73],
      [50, 95],
      [11, 73],
      [11, 27],
      [50, 21],
      [77, 68],
      [23, 68],
    ],
    lines: [
      [0, 1],
      [1, 2],
      [2, 3],
      [3, 4],
      [4, 5],
      [5, 0],
      [6, 7],
      [7, 8],
      [8, 6],
      [6, 0],
      [6, 1],
      [6, 5],
      [7, 1],
      [7, 2],
      [7, 3],
      [8, 3],
      [8, 4],
      [8, 5],
    ],
  },
};

// The whole figure takes as long as this, in ms
const DRAWING_TIME = 700;

/** Draws a figure like the ones in the game's sky of skills, star by star when it appears. */
@Component({
  selector: 'app-constellation',
  templateUrl: './constellation.component.html',
  styleUrls: ['./constellation.component.scss'],
  changeDetection: ChangeDetectionStrategy.OnPush,
  standalone: false,
})
export class ConstellationComponent {
  public lines: { from: number[]; to: number[]; delay: string }[] = [];
  public stars: { at: string; delay: string; fall: string }[] = [];

  @Input() public set shape(name: string) {
    const { stars, lines } = SHAPES[name];
    const delay = (line: number) => `${(line / lines.length) * DRAWING_TIME}ms`;
    this.lines = lines.map(([from, to], i) => ({
      from: stars[from],
      to: stars[to],
      delay: delay(i),
    }));
    // Every star lights up along with the first line that reaches it
    this.stars = stars.map(([x, y], i) => ({
      at: `translate(${x}px, ${y}px)`,
      delay: delay(lines.findIndex(line => line.includes(i))),
      // Not all the same, by any number that looks random enough
      fall: `${18 + ((i * 37) % 30)}px`,
    }));
  }
}
