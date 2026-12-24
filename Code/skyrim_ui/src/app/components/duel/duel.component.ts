import {
  ChangeDetectionStrategy,
  Component,
  HostBinding,
  HostListener,
  OnDestroy,
  OnInit,
} from '@angular/core';
import { takeUntil } from 'rxjs';
import { MOVES, compareMoves } from '../../models/interaction';
import { ClientService } from '../../services/client.service';
import { DestroyService } from '../../services/destroy.service';
import { InteractionService } from '../../services/interaction.service';
import { Sound, SoundService } from '../../services/sound.service';

/** The hands shake at the same pace, see HandMoves in the client. */
const BEAT = 450;
/** Long enough to look at both hands. */
const REACTION_DELAY = 1500;

/** Rock, paper, scissors. Nobody gets to see the other's move before making their own. */
@Component({
  selector: 'app-duel',
  templateUrl: './duel.component.html',
  styleUrls: ['./duel.component.scss'],
  providers: [DestroyService],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class DuelComponent implements OnInit, OnDestroy {
  readonly moves = MOVES;
  readonly name = this.interactions.nameOf(this.interactions.partnerId);
  public ownMove: number | null = null;
  /** Only set once it may be seen. */
  public otherMove: number | null = null;
  /** Counts to three before both moves are shown. */
  public beat = 0;
  public ownScore = 0;
  public otherScore = 0;
  public result: 'WON' | 'LOST' | 'DRAW' | null = null;
  public hasLeft = false;
  /** The panel makes room while the characters' hands are what to look at. */
  @HostBinding('class.watching') public isWatching = false;

  private readonly pending: number[] = [];
  private timer?: ReturnType<typeof setTimeout>;

  public constructor(
    private readonly client: ClientService,
    private readonly destroy$: DestroyService,
    private readonly interactions: InteractionService,
    private readonly sound: SoundService,
  ) {}

  public ngOnInit(): void {
    this.interactions.move$.pipe(takeUntil(this.destroy$)).subscribe(move => {
      this.pending.push(move);
      this.reveal();
    });
    this.interactions.partnerLeft$
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => (this.hasLeft = true));
  }

  public ngOnDestroy(): void {
    clearTimeout(this.timer);
    if (!this.hasLeft) {
      this.interactions.leaveGame();
    }
  }

  public play(move: number): void {
    // Picking again after a round starts the next one
    if (
      this.hasLeft ||
      this.isWatching ||
      (this.ownMove !== null && !this.result)
    ) {
      return;
    }
    this.result = null;
    this.otherMove = null;
    this.ownMove = move;
    this.sound.play(Sound.Ok);
    this.interactions.move(move);
    this.reveal();
  }

  public close(): void {
    this.sound.play(Sound.Cancel);
    this.client.deactivate();
  }

  private reveal(): void {
    if (
      this.ownMove === null ||
      this.result ||
      this.beat ||
      !this.pending.length
    ) {
      return;
    }
    this.interactions.react(MOVES[this.ownMove]);
    this.count();
  }

  private count(): void {
    this.beat++;
    this.isWatching = true;
    this.sound.play(Sound.Focus);
    this.timer = setTimeout(() => {
      if (this.beat < 3) {
        this.count();
        return;
      }
      this.beat = 0;
      this.otherMove = this.pending.shift()!;
      const winner = compareMoves(this.ownMove!, this.otherMove);
      this.result = winner > 0 ? 'WON' : winner < 0 ? 'LOST' : 'DRAW';
      this.ownScore += winner > 0 ? 1 : 0;
      this.otherScore += winner < 0 ? 1 : 0;
      this.sound.play(winner < 0 ? Sound.Fail : Sound.Success);
      this.timer = setTimeout(() => {
        this.isWatching = false;
        if (winner) {
          this.interactions.react(winner > 0 ? 'LAUGH' : 'SURRENDER');
        }
      }, REACTION_DELAY);
    }, BEAT);
  }

  @HostListener('window:keydown', ['$event'])
  // @ts-ignore
  private onKeyDown(event: KeyboardEvent): void {
    // 1 to 3, by code: the overlay doesn't pass on the characters
    if (event.keyCode >= 49 && event.keyCode <= 51) {
      this.play(event.keyCode - 49);
    } else if (event.keyCode === 27) {
      this.close();
    } else {
      return;
    }
    event.stopPropagation();
    event.preventDefault();
  }
}
