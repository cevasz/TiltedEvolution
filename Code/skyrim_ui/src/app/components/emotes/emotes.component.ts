import {
  ChangeDetectionStrategy,
  ChangeDetectorRef,
  Component,
  HostListener,
  OnDestroy,
  OnInit,
} from '@angular/core';
import { BODY, EMOTES, starsOf } from '../../models/emotes';
import { ClientService } from '../../services/client.service';
import { InteractionService } from '../../services/interaction.service';
import { Sound, SoundService } from '../../services/sound.service';

const OPEN_KEY = 'b';
/** Holding the key for longer than this and letting go picks an emote, in milliseconds. */
const HOLD_TIME = 300;
/** How far from the middle the mouse has to be, in relation to the height of the screen. */
const DEAD_ZONE = 0.09;

/** A wheel of constellations, each one dances what the player would. */
@Component({
  selector: 'app-emotes',
  templateUrl: './emotes.component.html',
  styleUrls: ['./emotes.component.scss'],
  changeDetection: ChangeDetectionStrategy.OnPush,
  standalone: false,
})
export class EmotesComponent implements OnInit, OnDestroy {
  public readonly emotes = EMOTES;
  public readonly body = BODY;
  public selected = -1;
  public time = 0;

  private readonly opened = performance.now();
  private frame = 0;
  /** Held keys come in again and again, and the game does not tell that apart. */
  private isKeyUp = false;

  public constructor(
    private readonly client: ClientService,
    private readonly interactions: InteractionService,
    private readonly sound: SoundService,
    private readonly changes: ChangeDetectorRef,
  ) {}

  public ngOnInit(): void {
    this.draw();
  }

  public ngOnDestroy(): void {
    cancelAnimationFrame(this.frame);
  }

  public starsOf(index: number): [number, number][] {
    return starsOf(EMOTES[index], index === this.selected ? this.time : 0.25);
  }

  /** The first one is at the top, clockwise from there. */
  public place(index: number): string {
    const angle = (index / EMOTES.length) * 2 * Math.PI;
    return `translate(${Math.sin(angle) * 33}vh, ${-Math.cos(angle) * 33}vh)`;
  }

  public choose(index: number): void {
    if (index >= 0) {
      this.sound.play(Sound.Ok);
      this.interactions.emote(index);
    }
    this.client.deactivate();
  }

  private select(index: number): void {
    if (index !== this.selected) {
      this.selected = index;
      this.sound.play(Sound.Focus);
    }
  }

  private draw(): void {
    this.time = (performance.now() - this.opened) / 1000;
    this.changes.markForCheck();
    this.frame = requestAnimationFrame(() => this.draw());
  }

  @HostListener('window:mousemove', ['$event'])
  // @ts-ignore
  private onMouseMove(event: MouseEvent): void {
    const x = event.clientX - window.innerWidth / 2;
    const y = event.clientY - window.innerHeight / 2;
    if (Math.hypot(x, y) < window.innerHeight * DEAD_ZONE) {
      return;
    }
    const turn = Math.atan2(x, -y) / (2 * Math.PI);
    this.select(
      Math.round(turn * EMOTES.length + EMOTES.length) % EMOTES.length,
    );
  }

  @HostListener('window:mousedown', ['$event'])
  // @ts-ignore
  private onMouseDown(event: MouseEvent): void {
    this.choose(event.button === 0 ? this.selected : -1);
  }

  @HostListener('window:keyup', ['$event'])
  // @ts-ignore
  private onKeyUp(event: KeyboardEvent): void {
    if (event.key.toLowerCase() !== OPEN_KEY) {
      return;
    }
    if (
      !this.isKeyUp &&
      performance.now() - this.opened > HOLD_TIME &&
      this.selected >= 0
    ) {
      this.choose(this.selected);
    }
    this.isKeyUp = true;
  }

  @HostListener('window:keydown', ['$event'])
  // @ts-ignore
  private onKeyDown(event: KeyboardEvent): void {
    const key = event.key.toLowerCase();
    if (key === OPEN_KEY && !this.isKeyUp) {
      return;
    }
    const number = Number(key);
    const step = { arrowright: 1, arrowleft: -1, d: 1, a: -1 }[key];
    if (number >= 1 && number <= EMOTES.length) {
      this.choose(number - 1);
    } else if (step) {
      const from = this.selected < 0 && step < 0 ? 0 : this.selected;
      this.select((from + step + EMOTES.length) % EMOTES.length);
    } else if (['enter', 'e'].includes(key)) {
      this.choose(this.selected);
    } else if (['escape', 'tab', OPEN_KEY].includes(key)) {
      this.choose(-1);
    } else {
      return;
    }
    event.preventDefault();
    event.stopPropagation();
  }
}
