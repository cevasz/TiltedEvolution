import { ChangeDetectionStrategy, Component, Input } from '@angular/core';

/** Two constellations, one per traveller. The friend's lights up once they're here. */
@Component({
  selector: 'app-constellations',
  templateUrl: './constellations.component.html',
  styleUrls: ['./constellations.component.scss'],
  changeDetection: ChangeDetectionStrategy.OnPush,
  standalone: false,
  host: { 'aria-hidden': 'true' },
})
export class ConstellationsComponent {
  @Input() public found = false;
}
