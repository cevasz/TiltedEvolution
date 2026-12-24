import {
  AfterViewInit,
  Component,
  ElementRef,
  EventEmitter,
  HostListener,
  OnDestroy,
  Output,
  ViewChild,
  ChangeDetectionStrategy,
} from '@angular/core';
import { TranslocoService } from '@jsverse/transloco';
import { firstValueFrom, Subscription } from 'rxjs';
import { fromFriendCode } from '../../models/friend-code';
import { View } from '../../models/view.enum';
import { ClientService } from '../../services/client.service';
import { ErrorService } from '../../services/error.service';
import { Sound, SoundService } from '../../services/sound.service';
import { StoreService } from '../../services/store.service';
import { UiRepository } from '../../store/ui.repository';

interface Friend {
  name: string;
  address: string;
}

@Component({
  selector: 'app-connect',
  templateUrl: './connect.component.html',
  styleUrls: ['./connect.component.scss'],
  changeDetection: ChangeDetectionStrategy.Eager,
  standalone: false,
})
export class ConnectComponent implements OnDestroy, AfterViewInit {
  public friends: Friend[] = [];
  public friendName = '';
  public address = '';
  public password = '';
  public savePassword = false;
  public hidePassword = true;
  public showOptions = false;

  public connecting = false;

  /** From the main menu this leads to the intro, together with a friend. */
  readonly inMainMenu = this.client.mainMenuChange.getValue();

  /** What friends type to add this player. */
  readonly ownCode$ = this.client.ownCodeChange.asObservable();

  @Output() public done = new EventEmitter<void>();

  public constructor(
    private readonly client: ClientService,
    private readonly sound: SoundService,
    private readonly errorService: ErrorService,
    private readonly storeService: StoreService,
    private readonly translocoService: TranslocoService,
    private readonly uiRepository: UiRepository,
  ) {
    this.connectionSubscription = this.client.connectionStateChange.subscribe(
      async state => {
        if (this.connecting) {
          this.connecting = false;

          if (state) {
            this.remember();
            this.sound.play(Sound.Success);
            this.done.next();
          } else if (this.errorService.getError() === '') {
            // show connection error when there is no more specific error
            const message = await firstValueFrom(
              this.translocoService.selectTranslate<string>(
                'COMPONENT.CONNECT.ERROR.CONNECTION',
              ),
            );
            await this.errorService.setError(message);
          }
        }
      },
    );

    this.protocolMismatchSubscription =
      this.client.protocolMismatchChange.subscribe(async state => {
        if (state) {
          this.connecting = false;
          const message = await firstValueFrom(
            this.translocoService.selectTranslate<string>(
              'COMPONENT.CONNECT.ERROR.VERSION_MISMATCH',
            ),
          );
          await this.errorService.setError(message);
        }
      });

    this.address = this.storeService.get('last_connected_address', '');
    this.password = this.storeService.get('last_connected_password', '');
    this.savePassword = this.password !== '';
    this.friends = JSON.parse(this.storeService.get('friends', '[]'));
  }

  public ngAfterViewInit(): void {
    setTimeout(() => {
      this.inputRef.nativeElement.focus();
      // The last code is there already, typing another one replaces it
      this.inputRef.nativeElement.select();
    }, 100);
  }

  public ngOnDestroy(): void {
    this.connectionSubscription.unsubscribe();
    this.protocolMismatchSubscription.unsubscribe();
  }

  async connect(): Promise<void> {
    const code = fromFriendCode(this.address);
    // A single word can only be a code with a typo
    const isTypo = !code && !/[.:]|^localhost$/.test(this.address.trim());
    const address = isTypo
      ? null
      : (code ?? this.address.trim()).match(/^(.+?)(?::([0-9]+))?$/);

    if (!address) {
      this.sound.play(Sound.Fail);
      const message = await firstValueFrom(
        this.translocoService.selectTranslate(
          'COMPONENT.CONNECT.ERROR.INVALID_ADDRESS',
        ),
      );
      await this.errorService.setError(message);
      return;
    }

    this.connecting = true;

    this.storeService.set('last_connected_address', this.address);
    if (this.savePassword) {
      this.storeService.set('last_connected_password', this.password);
    } else {
      this.storeService.remove('last_connected_password');
    }

    this.sound.play(Sound.Ok);
    const port = address[2] ? Number.parseInt(address[2]) : 10578;
    if (this.password) {
      this.client.connect(address[1], port, this.password);
    } else {
      this.client.meet(address[1], port);
    }
  }

  public host(): void {
    this.connecting = true;
    this.friendName = '';
    this.sound.play(Sound.Ok);
    this.client.hostGame();
  }

  public join(friend: Friend): void {
    this.friendName = friend.name;
    this.password = '';
    this.address = friend.address;
    this.connect();
  }

  public forget(friend: Friend): void {
    this.saveFriends(this.friends.filter(f => f !== friend));
  }

  /** Keeps the friend's address under their name, once it's known to work. */
  private remember(): void {
    const name = this.friendName.trim();
    if (name) {
      this.saveFriends([
        ...this.friends.filter(f => f.name !== name),
        { name, address: this.address.trim() },
      ]);
    }
  }

  private saveFriends(friends: Friend[]): void {
    this.friends = friends;
    this.storeService.set('friends', JSON.stringify(friends));
  }

  public cancel(): void {
    this.sound.play(Sound.Cancel);
    this.done.next();
  }

  public openServerList(): void {
    this.uiRepository.openView(View.SERVER_LIST);
  }

  @ViewChild('input')
  private inputRef!: ElementRef;

  private connectionSubscription: Subscription;

  private protocolMismatchSubscription: Subscription;

  @HostListener('window:keydown.escape', ['$event'])
  // @ts-ignore
  private activate(event: KeyboardEvent): void {
    if (this.errorService.getError()) {
      this.errorService.removeError();
    } else {
      this.done.next();
    }

    event.stopPropagation();
    event.preventDefault();
  }
}
