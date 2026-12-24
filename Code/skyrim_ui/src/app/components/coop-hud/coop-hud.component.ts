import { ChangeDetectionStrategy, Component, OnInit } from '@angular/core';
import { interval, takeUntil } from 'rxjs';
import { Downed } from '../../models/downed';
import { Grave, GraveDirection } from '../../models/grave';
import { Interaction } from '../../models/interaction';
import { ClientService } from '../../services/client.service';
import { DestroyService } from '../../services/destroy.service';
import {
  Announcement,
  InteractionService,
} from '../../services/interaction.service';
import { StoreService } from '../../services/store.service';

type Tip = 'TOGETHER' | 'LOOT' | 'ENEMIES' | 'GRAVE';

const TIP_DURATION = 7000;
const ANNOUNCEMENT_DURATION = 4500;
// Holding the key takes 3 seconds. In case their connection drops in the middle of it
const HELP_TIMEOUT = 4500;
// The game's compass: what it shows to each side of where the player faces, and how far apart that is in vh
const COMPASS_ANGLE = 47;
const COMPASS_SCALE = 0.418;
// The distance is only told when looking right at it
const FACING_ANGLE = 10;

interface Fallen extends Downed {
  /** What it started with. */
  total: number;
}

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
  readonly Interaction = Interaction;
  readonly active$ = this.client.activationStateChange.asObservable();
  readonly question$ = this.interactions.question$;
  /** While the player is down. */
  public own: Fallen | null = null;
  public friends: Fallen[] = [];
  /** Who is helping the player up. */
  public helper = '';
  /** How far the player is with helping, being helped or giving up, from 0 to 1. */
  public help = 0;
  /** Both hold on to each other. */
  public isTogether = false;
  /** Plays once each time a friend gets the player back up. */
  public isRising = false;
  public marker: { x: string; distance: number | null } | null = null;
  public announcement: Announcement | null = null;
  public tip: Tip | null = null;

  private hasGrave = false;
  private helperTimer?: ReturnType<typeof setTimeout>;
  private readonly announcements: Announcement[] = [];
  private readonly tips: Tip[] = [];

  public constructor(
    private readonly client: ClientService,
    private readonly destroy$: DestroyService,
    private readonly interactions: InteractionService,
    private readonly store: StoreService,
  ) {}

  public ngOnInit(): void {
    this.client.togetherChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.explain('TOGETHER', 'LOOT', 'ENEMIES'));
    this.client.downedChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(downed => this.onDowned(downed));
    this.client.helpedChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(({ playerId, state }) => this.onHelped(playerId, state));
    this.client.revivingChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(({ percent, isTogether }) => {
        this.help = percent / 100;
        this.isTogether = isTogether;
      });
    this.client.helpedUpChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(id =>
        this.interactions.announce('HELPED', { name: this.nameOf(id) }, true),
      );
    this.client.graveChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(grave => this.onGrave(grave));
    this.client.graveDirectionChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(direction => this.onGraveDirection(direction));
    this.interactions.announcement$
      .pipe(takeUntil(this.destroy$))
      .subscribe(announcement => {
        this.announcements.push(announcement);
        if (!this.announcement) {
          this.showNextAnnouncement();
        }
      });
    this.client.connectionStateChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(connected => {
        if (!connected) {
          this.own = null;
          this.helper = '';
          this.friends = [];
          this.hasGrave = false;
          this.marker = null;
        }
      });
    interval(1000)
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.countDown());
  }

  public nameOf(playerId: number): string {
    return this.interactions.nameOf(playerId);
  }

  public answer(accepted: boolean): void {
    this.interactions.answer(accepted);
  }

  private onDowned(downed: Downed): void {
    const fallen = { ...downed, total: downed.seconds };
    if (downed.playerId === this.client.localPlayerId) {
      this.own = downed.seconds > 0 ? fallen : null;
      this.helper = '';
      return;
    }
    this.friends = this.friends.filter(f => f.playerId !== downed.playerId);
    if (downed.seconds > 0) {
      this.friends = [...this.friends, fallen];
    }
  }

  private onHelped(playerId: number, state: number): void {
    const name = this.nameOf(playerId);
    clearTimeout(this.helperTimer);
    this.helper = state === 1 ? name : '';
    if (state === 1) {
      this.helperTimer = setTimeout(() => (this.helper = ''), HELP_TIMEOUT);
    } else if (state === 2) {
      this.own = null;
      this.isRising = true;
      this.interactions.announce('RISEN', { name }, true);
    }
  }

  private countDown(): void {
    const tick = (f: Fallen) => ({ ...f, seconds: f.seconds - 1 });
    // The game decides when time is up, the last star just stays out until then
    if (this.own?.seconds > 0) {
      this.own = tick(this.own);
    }
    if (this.friends.length) {
      this.friends = this.friends.map(tick).filter(f => f.seconds > 0);
    }
  }

  private onGrave({ gold, place, recovered }: Grave): void {
    this.hasGrave = gold > 0;
    this.marker = null;
    if (recovered > 0) {
      this.interactions.announce('GOLD_RECOVERED', { gold: recovered });
    } else if (gold > 0) {
      this.interactions.announce(place ? 'GOLD_LOST_AT' : 'GOLD_LOST', {
        gold,
        place,
      });
      this.explain('GRAVE');
    }
  }

  private onGraveDirection({ distance, angle }: GraveDirection): void {
    const fromFront = ((((angle + 180) % 360) + 360) % 360) - 180;
    this.marker =
      this.hasGrave && distance >= 0 && Math.abs(fromFront) <= COMPASS_ANGLE
        ? {
            x: `${fromFront * COMPASS_SCALE}vh`,
            distance: Math.abs(fromFront) <= FACING_ANGLE ? distance : null,
          }
        : null;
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

  private showNextAnnouncement(): void {
    this.announcement = this.announcements.shift() ?? null;
    if (this.announcement) {
      setTimeout(() => this.showNextAnnouncement(), ANNOUNCEMENT_DURATION);
    }
  }
}
