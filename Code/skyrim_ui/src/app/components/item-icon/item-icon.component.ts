import { Component, Input, ChangeDetectionStrategy } from '@angular/core';

const ARMOR = 'M8 3l2 2h4l2-2 5 3-2 5-2-1v11H7V10l-2 1-2-5z';
const BOOK =
  'M7 3h12v14H7a1.5 1.5 0 0 0 0 3h12v1.5H7A3 3 0 0 1 4 18.5V6a3 3 0 0 1 3-3z';
const SCROLL =
  'M7 3h11a2.5 2.5 0 0 1 2.5 2.5V8H17v10a3 3 0 0 1-3 3H5.5A2.5 2.5 0 0 1 3 18.5V17h4z';
const LEAF =
  'M20 3C9 3 4 8 4 14c0 1.5.4 3 1 4l-2 2.7L4.5 22l2.1-2.9c1.1.6 2.4.9 3.9.9C17 20 20 13 20 3z';
const SACK =
  'M9 3h6l-1.5 4C18 9 20 13 20 16.5 20 20 17 21 12 21s-8-1-8-4.5C4 13 6 9 10.5 7z';

/** By the game's form types, and the names of the stash filters. */
const PATHS: Record<string, string> = {
  ALL: 'M4 5h16v2H4zM4 11h16v2H4zM4 17h16v2H4z',
  WEAPONS:
    'M18.5 3H21v2.5L10.8 15.7l-2.5-2.5zM6.2 12.2l5.6 5.6-1.3 1.3-2-2-3 3.9-2.5-2.5 3.9-3-2-2z',
  42: 'M21 3l-1.5 6-1.7-1.7L8 17.1V20l-2 2-1-3-3-1 2-2h2.9l9.8-9.8L15 4.5z',
  ARMOR,
  POTIONS:
    'M9.5 2h5v2H14v4.5l4.6 8A3 3 0 0 1 16 21H8a3 3 0 0 1-2.6-4.5l4.6-8V4h-.5z',
  30: LEAF,
  BOOKS: BOOK,
  23: SCROLL,
  52: 'M12 2l5.5 7L12 22 6.5 9z',
  MISC: SACK,
  ROCK: 'M3 13l3.5-7L13 4l6 3 3 6-3 5.5L9 20z',
  PAPER: SCROLL,
  SCISSORS:
    'M6.5 14.5a3.5 3.5 0 1 0 2.9 1.6L12 13.5l2.6 2.6a3.5 3.5 0 1 0 1.9-1.5L7 2l-1 4 4.2 5.7-2.1 2.1a3.5 3.5 0 0 0-1.6-.3zm0 2a1.5 1.5 0 1 1 0 3 1.5 1.5 0 0 1 0-3zm11 0a1.5 1.5 0 1 1 0 3 1.5 1.5 0 0 1 0-3zM17 2l1 4-3.5 4.8-1.7-2.3z',
};
const TYPES: Record<number, string> = {
  41: 'WEAPONS',
  26: 'ARMOR',
  46: 'POTIONS',
  27: 'BOOKS',
};

@Component({
  selector: 'app-item-icon',
  template: `<svg viewBox="0 0 24 24" aria-hidden="true">
    <path [attr.d]="path" fill-rule="evenodd" />
  </svg>`,
  styles: `
    :host {
      display: inline-flex;
    }
    svg {
      width: 1em;
      height: 1em;
      fill: currentColor;
    }
  `,
  changeDetection: ChangeDetectionStrategy.OnPush,
  standalone: false,
})
export class ItemIconComponent {
  public path = '';

  @Input() public set icon(icon: string | number) {
    this.path = PATHS[icon] ?? PATHS[TYPES[icon as number]] ?? PATHS['MISC'];
  }
}
