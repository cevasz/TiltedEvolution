import {
  ChangeDetectionStrategy,
  Component,
  ElementRef,
  EventEmitter,
  HostListener,
  OnDestroy,
  OnInit,
  Output,
} from '@angular/core';
import { combineLatest, takeUntil } from 'rxjs';
import { StashItem } from '../../models/stash-item';
import { ClientService } from '../../services/client.service';
import { DestroyService } from '../../services/destroy.service';
import { InteractionService } from '../../services/interaction.service';
import { Sound, SoundService } from '../../services/sound.service';

/** The game's form types each filter shows. */
const FILTERS = {
  ALL: [],
  WEAPONS: [41, 42],
  ARMOR: [26],
  POTIONS: [46, 30],
  BOOKS: [23, 27],
  MISC: [31, 32, 33, 45, 52],
};
type Filter = keyof typeof FILTERS;

interface Side {
  isOwn: boolean;
  title: string;
  empty: string;
  items: StashItem[];
  selected: number;
  /** Id of what just came over from the other side. */
  fresh?: number;
}

// The first lists all come in while the panels open
const OPENING_TIME = 600;

/** Chest the party shares, kept by the server between sessions. Trades go through it too. */
@Component({
  selector: 'app-stash',
  templateUrl: './stash.component.html',
  styleUrls: ['./stash.component.scss'],
  providers: [DestroyService],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class StashComponent implements OnInit, OnDestroy {
  readonly filters = Object.keys(FILTERS) as Filter[];
  readonly partner = this.interactions.isTrading
    ? this.interactions.nameOf(this.interactions.partnerId)
    : '';
  readonly sides: [Side, Side] = [
    { isOwn: true, title: 'OWN', empty: 'OWN_EMPTY', items: [], selected: 0 },
    {
      isOwn: false,
      title: this.partner ? 'TRADE' : 'STORED',
      empty: 'EMPTY',
      items: [],
      selected: 0,
    },
  ];
  public active = this.sides[0];
  public filter: Filter = 'ALL';
  public refused = false;

  private readonly openedAt = Date.now();

  @Output() public done = new EventEmitter<void>();

  public constructor(
    private readonly client: ClientService,
    private readonly destroy$: DestroyService,
    private readonly element: ElementRef<HTMLElement>,
    private readonly interactions: InteractionService,
    private readonly sound: SoundService,
  ) {}

  public ngOnInit(): void {
    combineLatest([this.client.ownItemsChange, this.client.stashChange])
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.fill());
    this.client.stashRefusedChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => {
        this.refused = true;
        this.sound.play(Sound.Fail);
      });
    this.client.openStash();
  }

  public ngOnDestroy(): void {
    this.interactions.isTrading = false;
  }

  public setFilter(filter: Filter): void {
    this.filter = filter;
    this.sides.forEach(side => (side.selected = 0));
    this.fill();
    this.sides.forEach(side => (side.fresh = undefined));
    this.sound.play(Sound.Focus);
  }

  public select(side: Side, index: number): void {
    this.active = side;
    side.selected = index;
  }

  public move(all: boolean): void {
    const item = this.active.items[this.active.selected];
    if (!item || item.missing) {
      return;
    }
    this.refused = false;
    this.sound.play(Sound.Ok);
    const count = all ? item.count : 1;
    if (this.active.isOwn) {
      this.client.depositItem(item.id, count);
    } else {
      this.client.withdrawItem(item.id, count);
    }
  }

  public close(): void {
    this.sound.play(Sound.Cancel);
    // Back to where it was opened from
    if (this.partner) {
      this.client.deactivate();
    } else {
      this.done.next();
    }
  }

  private fill(): void {
    const [own, stored] = this.sides;
    this.show(own, this.client.ownItemsChange.getValue());
    this.show(stored, this.client.stashChange.getValue());
    this.sides.forEach(
      s => (s.selected = Math.max(0, Math.min(s.selected, s.items.length - 1))),
    );
  }

  private show(side: Side, all: StashItem[]): void {
    const items = this.filtered(all);
    // Not by id, own items move around in the inventory
    const isSame = (a: StashItem, b: StashItem) =>
      a.name === b.name && a.quality === b.quality;
    const fresh = items.find(
      i => i.count > (side.items.find(old => isSame(old, i))?.count ?? 0),
    );
    if (Date.now() - this.openedAt > OPENING_TIME) {
      side.fresh = fresh?.id;
    }
    side.items = items;
  }

  private filtered(items: StashItem[]): StashItem[] {
    const types: number[] = FILTERS[this.filter];
    return items
      .filter(i => this.filter === 'ALL' || types.includes(i.type))
      .sort((a, b) => a.name.localeCompare(b.name));
  }

  @HostListener('window:keydown', ['$event'])
  // @ts-ignore
  private onKeyDown(event: KeyboardEvent): void {
    // The overlay only passes on key codes that can be relied on, not the characters
    switch (event.keyCode) {
      case 27:
        this.close();
        break;
      case 38:
      case 87:
        this.step(-1);
        break;
      case 40:
      case 83:
        this.step(1);
        break;
      case 37:
      case 65:
        this.active = this.sides[0];
        break;
      case 39:
      case 68:
        this.active = this.sides[1];
        break;
      case 81:
        this.setFilter(
          this.filters[
            (this.filters.indexOf(this.filter) + 1) % this.filters.length
          ],
        );
        break;
      case 13:
      case 69:
        this.move(false);
        break;
      case 82:
        this.move(true);
        break;
      default:
        return;
    }
    event.stopPropagation();
    event.preventDefault();
  }

  private step(step: number): void {
    const { items, selected } = this.active;
    this.active.selected = Math.max(
      0,
      Math.min(selected + step, items.length - 1),
    );
    setTimeout(() =>
      this.element.nativeElement
        .querySelector('.active .selected')
        ?.scrollIntoView({ block: 'nearest' }),
    );
  }
}
