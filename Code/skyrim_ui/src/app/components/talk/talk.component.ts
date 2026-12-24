import {
  ChangeDetectionStrategy,
  Component,
  HostListener,
  OnDestroy,
} from '@angular/core';
import { GESTURES, Interaction } from '../../models/interaction';
import { ClientService } from '../../services/client.service';
import { InteractionService } from '../../services/interaction.service';
import { Sound, SoundService } from '../../services/sound.service';

const TOPICS = ['TRADE', 'DUEL', 'DICE', 'GESTURES', 'BYE'] as const;

/** Talking to another player works like talking to anyone else in the game. */
@Component({
  selector: 'app-talk',
  templateUrl: './talk.component.html',
  styleUrls: ['./talk.component.scss'],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class TalkComponent implements OnDestroy {
  readonly asked$ = this.interactions.asked$;
  readonly name = this.interactions.nameOf(this.interactions.partnerId);
  public topics: readonly string[] = TOPICS;
  public selected = 0;

  // The key that started the conversation is still down
  private isKeyReleased = false;

  public constructor(
    private readonly client: ClientService,
    private readonly interactions: InteractionService,
    private readonly sound: SoundService,
  ) {}

  public ngOnDestroy(): void {
    this.interactions.cancelQuestion();
  }

  public choose(topic: string): void {
    this.sound.play(Sound.Ok);
    switch (topic) {
      case 'TRADE':
        this.interactions.ask(Interaction.ASK_TRADE);
        break;
      case 'DUEL':
        this.interactions.ask(Interaction.ASK_GAME);
        break;
      case 'DICE':
        this.interactions.rollDice();
        this.client.deactivate();
        break;
      case 'GESTURES':
        this.show(GESTURES);
        break;
      case 'BYE':
        this.client.deactivate();
        break;
      default:
        this.interactions.gesture(
          (GESTURES as readonly string[]).indexOf(topic),
        );
        this.client.deactivate();
    }
  }

  public back(): void {
    this.sound.play(Sound.Cancel);
    if (this.asked$.getValue() !== null) {
      this.interactions.cancelQuestion();
    } else if (this.topics !== TOPICS) {
      this.show(TOPICS);
    } else {
      this.client.deactivate();
    }
  }

  private show(topics: readonly string[]): void {
    this.topics = topics;
    this.selected = 0;
  }

  @HostListener('window:keyup')
  // @ts-ignore
  private onKeyUp(): void {
    this.isKeyReleased = true;
  }

  @HostListener('window:keydown', ['$event'])
  // @ts-ignore
  private onKeyDown(event: KeyboardEvent): void {
    // The overlay only passes on key codes that can be relied on, not the characters
    switch (event.keyCode) {
      case 27:
        this.back();
        break;
      case 38:
      case 87:
        this.select(-1);
        break;
      case 40:
      case 83:
        this.select(1);
        break;
      case 13:
      case 69:
        if (this.isKeyReleased && this.asked$.getValue() === null) {
          this.isKeyReleased = false;
          this.choose(this.topics[this.selected]);
        }
        break;
      default: {
        // 1 to 9 pick a topic right away
        const topic = this.topics[event.keyCode - 49];
        if (!topic || this.asked$.getValue() !== null) {
          return;
        }
        this.choose(topic);
      }
    }
    event.stopPropagation();
    event.preventDefault();
  }

  private select(step: number): void {
    const count = this.topics.length;
    this.selected = (this.selected + step + count) % count;
    this.sound.play(Sound.Focus);
  }
}
