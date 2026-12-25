import { Injectable, OnDestroy } from '@angular/core';
import { TranslocoService } from '@jsverse/transloco';
import { BehaviorSubject, Subject, takeUntil } from 'rxjs';
import {
  GESTURES,
  Interaction,
  Question,
  REACTIONS,
} from '../models/interaction';
import { View } from '../models/view.enum';
import { UiRepository } from '../store/ui.repository';
import { ClientService } from './client.service';
import { GroupService } from './group.service';
import { Sound, SoundService } from './sound.service';

// As long as the game listens for the answer, see CoopService
const QUESTION_TIME = 20000;
const STORY_QUESTION_TIME = 60000;
// Leaves the other side time to say that nobody answered
const ANSWER_TIME = QUESTION_TIME + 3000;

export interface Announcement {
  title: string;
  text?: string;
  /** What the player and the friend rolled. */
  dice?: [number, number];
}

/** What players do with each other after talking: trades, games, dice and gestures. */
@Injectable({ providedIn: 'root' })
export class InteractionService implements OnDestroy {
  /** Who the player is talking to, trading or playing with. */
  public partnerId = 0;
  public isTrading = false;
  /** What the partner was asked and hasn't answered yet. */
  public readonly asked$ = new BehaviorSubject<Question | null>(null);
  /** What a friend asks from the player. */
  public readonly question$ = new BehaviorSubject<{
    playerId: number;
    kind: Question;
    quest?: string;
  } | null>(null);
  /** The partner's moves, they may be a round ahead. */
  public readonly move$ = new Subject<number>();
  public readonly partnerLeft$ = new Subject<void>();
  public readonly announcement$ = new Subject<Announcement>();

  private askTimer?: ReturnType<typeof setTimeout>;
  private questionTimer?: ReturnType<typeof setTimeout>;
  private readonly destroy$ = new Subject<void>();

  public constructor(
    private readonly client: ClientService,
    private readonly groupService: GroupService,
    private readonly sound: SoundService,
    private readonly transloco: TranslocoService,
    private readonly ui: UiRepository,
  ) {
    client.talkChange.pipe(takeUntil(this.destroy$)).subscribe(playerId => {
      this.partnerId = playerId;
      this.ui.openView(View.TALK);
    });
    client.emotesChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(() => this.ui.openView(View.EMOTES));
    client.interactionChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(i => this.onInteraction(i.playerId, i.kind, i.value, i.quest));
    client.answerChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(accepted => this.answer(accepted));
    client.connectionStateChange
      .pipe(takeUntil(this.destroy$))
      .subscribe(connected => {
        if (!connected) {
          this.setQuestion(null);
          this.asked$.next(null);
          this.partnerLeft$.next();
        }
      });
  }

  public ngOnDestroy(): void {
    this.destroy$.next();
  }

  public nameOf(playerId: number): string {
    return (
      this.groupService.getMembers().find(p => p.id === playerId)?.name ?? ''
    );
  }

  public ask(kind: Question): void {
    this.asked$.next(kind);
    this.client.interact(this.partnerId, kind, 0);
    clearTimeout(this.askTimer);
    this.askTimer = setTimeout(() => this.onDeclined(), ANSWER_TIME);
  }

  public cancelQuestion(): void {
    clearTimeout(this.askTimer);
    if (this.asked$.getValue() !== null) {
      this.asked$.next(null);
      this.client.interact(this.partnerId, Interaction.DECLINE, 0);
    }
  }

  public answer(accepted: boolean): void {
    const question = this.question$.getValue();
    if (!question) {
      return;
    }
    this.setQuestion(null);
    this.client.interact(
      question.playerId,
      accepted ? Interaction.ACCEPT : Interaction.DECLINE,
      question.kind,
    );
    if (accepted && question.kind === Interaction.ASK_STORY) {
      this.announce('CATCHING_UP');
    } else if (accepted) {
      this.partnerId = question.playerId;
      this.begin(question.kind);
    }
  }

  public move(move: number): void {
    this.client.interact(this.partnerId, Interaction.MOVE, move);
  }

  public leaveGame(): void {
    this.client.interact(this.partnerId, Interaction.DECLINE, 0);
  }

  public rollDice(): void {
    const roll = () => 1 + Math.floor(Math.random() * 20);
    const own = roll();
    let other = roll();
    while (other === own) {
      other = roll();
    }
    this.client.interact(this.partnerId, Interaction.DICE, own * 100 + other);
    this.showDice(this.partnerId, own, other);
  }

  public gesture(gesture: number): void {
    this.client.interact(this.partnerId, Interaction.GESTURE, gesture);
  }

  /** An index of EMOTES. Meant for everybody, nobody in particular. */
  public emote(emote: number): void {
    const first = GESTURES.length + REACTIONS.length;
    this.client.interact(0, Interaction.GESTURE, first + emote);
  }

  public react(reaction: (typeof REACTIONS)[number]): void {
    this.gesture(GESTURES.length + REACTIONS.indexOf(reaction));
  }

  public announce(key: string, params: object = {}, hasTitle = false): void {
    const translate = (k: string) =>
      this.transloco.translate(`COMPONENT.COOP_HUD.${k}`, params);
    this.announcement$.next(
      hasTitle
        ? { title: translate(`${key}.TITLE`), text: translate(`${key}.TEXT`) }
        : { title: '', text: translate(key) },
    );
  }

  private onInteraction(
    playerId: number,
    kind: Interaction,
    value: number,
    quest?: string,
  ): void {
    switch (kind) {
      case Interaction.ASK_STORY:
        this.setQuestion({ playerId, kind, quest });
        this.sound.play(Sound.Focus);
        break;
      case Interaction.ASK_TRADE:
      case Interaction.ASK_GAME:
        // Both had the same idea
        if (this.asked$.getValue() === kind && this.partnerId === playerId) {
          this.begin(kind);
          return;
        }
        this.setQuestion({ playerId, kind });
        this.sound.play(Sound.Focus);
        break;
      case Interaction.ACCEPT:
        if (this.asked$.getValue() === value && this.partnerId === playerId) {
          this.begin(value);
        }
        break;
      case Interaction.DECLINE:
        if (this.question$.getValue()?.playerId === playerId) {
          this.setQuestion(null);
        }
        if (this.partnerId === playerId) {
          this.onDeclined();
        }
        break;
      case Interaction.MOVE:
        if (this.partnerId === playerId) {
          this.move$.next(value);
        }
        break;
      case Interaction.DICE:
        this.showDice(playerId, value % 100, Math.floor(value / 100));
        break;
    }
  }

  private onDeclined(): void {
    clearTimeout(this.askTimer);
    if (this.asked$.getValue() !== null) {
      this.asked$.next(null);
      this.announce('DECLINED', { name: this.nameOf(this.partnerId) });
    } else {
      this.partnerLeft$.next();
    }
  }

  private begin(kind: Question): void {
    clearTimeout(this.askTimer);
    this.asked$.next(null);
    this.setQuestion(null);
    this.sound.play(Sound.Success);
    this.isTrading = kind === Interaction.ASK_TRADE;
    if (this.isTrading) {
      this.react('GIVE');
    }
    this.ui.openView(this.isTrading ? View.STASH : View.DUEL);
  }

  private setQuestion(question: typeof this.question$.value) {
    clearTimeout(this.questionTimer);
    this.question$.next(question);
    if (question) {
      this.questionTimer = setTimeout(
        () => this.answer(false),
        question.kind === Interaction.ASK_STORY
          ? STORY_QUESTION_TIME
          : QUESTION_TIME,
      );
    }
  }

  private showDice(playerId: number, own: number, other: number): void {
    const name = this.nameOf(playerId);
    this.announcement$.next({
      title: '',
      text: this.transloco.translate(
        `COMPONENT.COOP_HUD.${own > other ? 'DICE_WON' : 'DICE_LOST'}`,
        { name, own, other },
      ),
      dice: [own, other],
    });
  }
}
