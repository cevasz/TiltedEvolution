import {
  ChangeDetectionStrategy,
  Component,
  Input,
  OnDestroy,
  OnInit,
} from '@angular/core';

const SIDES = 20;
const ROLL_INTERVAL = 80;
const ROLLS = 14;

/** Rolls for a moment before it shows what it landed on. */
@Component({
  selector: 'app-die',
  template: `<app-constellation
      shape="DIE"
      [class.won]="hasLanded && isHigher"
    ></app-constellation
    ><span [class.landed]="hasLanded">{{ shown }}</span>`,
  styleUrls: ['./die.component.scss'],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class DieComponent implements OnInit, OnDestroy {
  @Input() public value = 0;
  @Input() public isHigher = false;
  public shown = SIDES;
  public hasLanded = false;

  private timer?: ReturnType<typeof setInterval>;

  public ngOnInit(): void {
    let rolls = 0;
    this.timer = setInterval(() => {
      this.hasLanded = ++rolls === ROLLS;
      this.shown = this.hasLanded
        ? this.value
        : 1 + Math.floor(Math.random() * SIDES);
      if (this.hasLanded) {
        clearInterval(this.timer);
      }
    }, ROLL_INTERVAL);
  }

  public ngOnDestroy(): void {
    clearInterval(this.timer);
  }
}
