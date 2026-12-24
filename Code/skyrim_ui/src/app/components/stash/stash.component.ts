import {
  ChangeDetectionStrategy,
  Component,
  EventEmitter,
  HostListener,
  OnInit,
  Output,
} from '@angular/core';
import { BehaviorSubject, combineLatest, map, takeUntil } from 'rxjs';
import { StashItem } from '../../models/stash-item';
import { ClientService } from '../../services/client.service';
import { DestroyService } from '../../services/destroy.service';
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

/** Chest the party shares, kept by the server between sessions. */
@Component({
  selector: 'app-stash',
  templateUrl: './stash.component.html',
  styleUrls: ['./stash.component.scss'],
  providers: [DestroyService],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class StashComponent implements OnInit {
  readonly filters = Object.keys(FILTERS) as Filter[];
  readonly filter$ = new BehaviorSubject<Filter>('ALL');
  readonly ownItems$ = this.filtered(this.client.ownItemsChange);
  readonly stash$ = this.filtered(this.client.stashChange);
  public refused = false;

  @Output() public done = new EventEmitter<void>();

  public constructor(
    private readonly client: ClientService,
    private readonly destroy$: DestroyService,
    private readonly sound: SoundService,
  ) {}

  public ngOnInit(): void {
    this.client.stashRefusedChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => {
        this.refused = true;
        this.sound.play(Sound.Fail);
      });
    this.client.openStash();
  }

  public setFilter(filter: Filter): void {
    this.filter$.next(filter);
    this.sound.play(Sound.Focus);
  }

  public deposit(item: StashItem, count: number): void {
    this.refused = false;
    this.sound.play(Sound.Ok);
    this.client.depositItem(item.id, count);
  }

  public withdraw(item: StashItem, count: number): void {
    this.refused = false;
    this.sound.play(Sound.Ok);
    this.client.withdrawItem(item.id, count);
  }

  public close(): void {
    this.sound.play(Sound.Cancel);
    this.done.next();
  }

  private filtered(items$: BehaviorSubject<StashItem[]>) {
    return combineLatest([items$, this.filter$]).pipe(
      map(([items, filter]) =>
        items
          .filter(i => filter === 'ALL' || FILTERS[filter].includes(i.type))
          .sort((a, b) => a.name.localeCompare(b.name)),
      ),
    );
  }

  @HostListener('window:keydown.escape', ['$event'])
  // @ts-ignore
  private activate(event: KeyboardEvent): void {
    this.close();
    event.stopPropagation();
    event.preventDefault();
  }
}
