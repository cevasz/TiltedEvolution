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
  /** Picking who to share the cart ride with. */
  public choosingFriend = false;

  /** In the lobby, waiting for the friend to show up. */
  readonly waiting$ = this.client.connectionStateChange.asObservable();
  readonly hostAddress$ = this.client.hostAddressChange.asObservable();

  public constructor(
    private readonly client: ClientService,
    private readonly sound: SoundService,
  ) {}

  public travelTogether(): void {
    this.sound.play(Sound.Ok);
    this.choosingFriend = true;
  }

  public startJourney(): void {
    this.sound.play(Sound.Ok);
    this.client.startJourney();
  }

  public leaveLobby(): void {
    this.sound.play(Sound.Cancel);
    this.client.disconnect();
  }

  public newCharacter(): void {
    this.sound.play(Sound.Ok);
    this.client.newCharacter();
  }

  public close(): void {
    this.sound.play(Sound.Cancel);
    this.client.deactivate();
  }
}
