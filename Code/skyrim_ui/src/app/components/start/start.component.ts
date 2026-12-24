import { ChangeDetectionStrategy, Component } from '@angular/core';
import { ClientService } from '../../services/client.service';
import { Sound, SoundService } from '../../services/sound.service';

/** Shown over the game's main menu, so nobody needs the console to start playing. */
@Component({
  selector: 'app-start',
  templateUrl: './start.component.html',
  styleUrls: ['./start.component.scss'],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class StartComponent {
  public constructor(
    private readonly client: ClientService,
    private readonly sound: SoundService,
  ) {}

  public newCharacter(): void {
    this.sound.play(Sound.Ok);
    this.client.newCharacter();
  }

  public close(): void {
    this.sound.play(Sound.Cancel);
    this.client.deactivate();
  }
}
