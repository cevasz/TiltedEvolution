import { ChangeDetectionStrategy, Component, OnInit } from '@angular/core';
import { interval, takeUntil } from 'rxjs';
import { Downed } from '../../models/downed';
import { Grave, GraveDirection } from '../../models/grave';
import { ClientService } from '../../services/client.service';
import { DestroyService } from '../../services/destroy.service';
import { GroupService } from '../../services/group.service';
import { StoreService } from '../../services/store.service';

type Tip = 'TOGETHER' | 'LOOT' | 'ENEMIES' | 'DOWNED' | 'GRAVE';

const TIP_DURATION = 9000;
const GRAVE_MESSAGE_DURATION = 6000;

/** What the game itself has no place for: fallen friends, lost gold, and a word on each the first time. */
@Component({
  selector: 'app-coop-hud',
  templateUrl: './coop-hud.component.html',
  styleUrls: ['./coop-hud.component.scss'],
  providers: [DestroyService],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class CoopHudComponent implements OnInit {
  readonly reviving$ = this.client.revivingChange.asObservable();
  /** Time left for the player, 0 while standing. */
  public ownSeconds = 0;
  public friends: Downed[] = [];
  public grave: Grave | null = null;
  public direction: GraveDirection | null = null;
  public showGraveMessage = false;
  public tip: Tip | null = null;

  private readonly tips: Tip[] = [];
  private graveTimer?: ReturnType<typeof setTimeout>;

  public constructor(
    private readonly client: ClientService,
    private readonly destroy$: DestroyService,
    private readonly groupService: GroupService,
    private readonly store: StoreService,
  ) {}

  public ngOnInit(): void {
    this.client.togetherChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.explain('TOGETHER', 'LOOT', 'ENEMIES'));
    this.client.downedChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(downed => this.onDowned(downed));
    this.client.graveChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(grave => this.onGrave(grave));
    this.client.graveDirectionChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(direction => (this.direction = direction));
    this.client.connectionStateChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(connected => {
        if (!connected) {
          this.ownSeconds = 0;
          this.friends = [];
          this.grave = null;
        }
      });
    interval(1000)
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.countDown());
  }

  public nameOf(playerId: number): string {
    return (
      this.groupService.getMembers().find(p => p.id === playerId)?.name ?? ''
    );
  }

  private onDowned({ playerId, seconds }: Downed): void {
    if (playerId === this.client.localPlayerId) {
      this.ownSeconds = seconds;
      return;
    }
    this.friends = this.friends.filter(f => f.playerId !== playerId);
    if (seconds > 0) {
      this.friends = [...this.friends, { playerId, seconds }];
      this.explain('DOWNED');
    }
  }

  private countDown(): void {
    if (this.ownSeconds > 0) {
      this.ownSeconds--;
    }
    if (this.friends.length) {
      this.friends = this.friends
        .map(f => ({ ...f, seconds: f.seconds - 1 }))
        .filter(f => f.seconds > 0);
    }
  }

  private onGrave(grave: Grave): void {
    this.grave = grave;
    this.direction = null;
    this.showGraveMessage = grave.gold > 0 || grave.recovered > 0;
    clearTimeout(this.graveTimer);
    this.graveTimer = setTimeout(
      () => (this.showGraveMessage = false),
      GRAVE_MESSAGE_DURATION,
    );
    if (grave.gold > 0) {
      this.explain('GRAVE');
    }
  }

  /** Shows each tip once ever, one after the other. */
  private explain(...tips: Tip[]): void {
    const seen: Tip[] = JSON.parse(this.store.get('tips_seen', '[]'));
    const news = tips.filter(t => !seen.includes(t));
    if (!news.length) {
      return;
    }
    this.store.set('tips_seen', JSON.stringify([...seen, ...news]));
    this.tips.push(...news);
    if (!this.tip) {
      this.showNextTip();
    }
  }

  private showNextTip(): void {
    this.tip = this.tips.shift() ?? null;
    if (this.tip) {
      setTimeout(() => this.showNextTip(), TIP_DURATION);
    }
  }
}
