import { createStore } from '@ngneat/elf';
import {
  addEntities,
  deleteEntities,
  getAllEntities,
  getEntity,
  selectAllEntities,
  updateEntities,
  withEntities,
} from '@ngneat/elf-entities';
import { EventEmitter } from 'events';
import { fromEvent } from 'rxjs';
import { MessageTypes } from '../services/chat.service';
import { Interaction } from '../models/interaction';
import { StashItem } from '../models/stash-item';
import { ErrorEvents } from '../services/error.service';
import { MockPlayer } from './mock-player';

let nextPlayerId = 1;

function mockItem(values: (string | number | boolean)[], id: number) {
  const [name, type, count, enchanted, quality, value, weight] = values;
  return {
    id,
    name,
    type,
    count,
    enchanted,
    quality,
    value,
    weight,
  } as StashItem;
}

const playerStore = createStore(
  { name: 'players' },
  withEntities<MockPlayer>(),
);

export class SkyrimtogetherMock extends EventEmitter implements SkyrimTogether {
  private connected = false;
  private active = false;
  private version = 'browser';
  private playerName = 'Local Player';
  private showEvents = true;
  private localPlayerId: number;
  private readonly ownItems = [
    ['Espada de acero', 41, 1, false, 2, 45, 10],
    ['Flecha de hierro', 42, 37, false, 0, 1, 0],
    ['Poción curativa menor', 46, 4, false, 0],
    ['Casco de cuero', 26, 1, true, 0, 60, 2],
    ['Flor de montaña azul', 30, 6, false, 0, 2, 0.1],
    ['Lingote de hierro', 32, 12, false, 0],
  ].map(mockItem);
  private readonly stash = [
    ['Arco largo de caza', 41, 1, true, 1, 530, 7],
    ['Pergamino de tormenta de fuego', 23, 2, false, 0, 500, 0.5],
    ['Gema de alma común', 52, 3, false, 0],
    ['Espada de otro mod', 41, 1, false, 0],
  ].map((item, id) => ({
    ...mockItem(item, id),
    id: id + 1,
    owner: 'Manu',
    missing: id === 3,
  }));
  public readonly players$ = playerStore.pipe(selectAllEntities());

  connect(host: string, port: number, password: string): void {
    if (!this.connected) {
      let error: ErrorEvents | boolean;
      switch (host) {
        case 't-port':
        case 't-host':
          error = true;
          break;
        case 't-password':
          if (password !== 'test') {
            error = { error: 'wrong_password' };
          }
          break;
        case 't-version':
          error = {
            error: 'wrong_version',
            data: {
              version: '[current-version]',
              expectedVersion: '[expected-version]',
            },
          };
          break;
        case 't-full':
          error = { error: 'server_full' };
          break;
        case 't-client-mods':
          error = { error: 'client_mods_disallowed', data: { mods: ['SKSE'] } };
          break;
        case 't-mods':
          error = {
            error: 'mods_mismatch',
            data: {
              mods: [
                ['missing.esp', '0'],
                ['remove.esp', '12'],
                ['missing_2.esp', '0'],
                ['remove_2.esp', '12'],
              ],
            },
          };
          break;
      }
      setTimeout(() => {
        this.emit(!!error ? 'disconnect' : 'connect');
        this.connected = !error;
        if (error && typeof error !== 'boolean') {
          this.emit('triggerError', JSON.stringify(error));
        } else {
          this.emit('setLocalPlayerId', (this.localPlayerId = nextPlayerId++));
        }
        for (const player of playerStore.query(getAllEntities())) {
          this.emit(
            'playerConnected',
            player.id,
            player.name,
            player.level,
            player.cellName,
          );
          this.emit('setPlayer3dLoaded', player.id, player.health);
        }
      }, 250);
    }
  }

  disconnect(): void {
    if (this.connected) {
      this.emit('disconnect');
      this.connected = false;
    }
  }

  reconnect(): void {
    throw new Error('NOT YET IMPLEMENTED');
  }

  revealPlayers(): void {
    this.sendMessage(MessageTypes.SYSTEM_MESSAGE, 'Revealing players...');
  }

  setTime(hours: number, minutes: number): void {
    this.sendMessage(
      MessageTypes.SYSTEM_MESSAGE,
      `Setting time to "${hours}:${minutes}"!`,
    );
  }

  sendMessage(type: MessageTypes, message: string): void {
    if (this.connected) {
      this.emit('message', type, message, this.playerName);
    }
  }

  deactivate(): void {
    this.active = false;
    this.emit('deactivate');
  }

  meet(host: string, port: number): void {
    this.connect(host, port, '');
  }

  hostGame(): void {
    this.emit('hostAddress', '100.64.0.1');
    this.connect('127.0.0.1', 10578, '');
  }

  newCharacter(): void {
    this.emit('mainMenu', false);
    this.emit('enterGame');
    this.emit('openConnect');
  }

  startJourney(): void {
    this.disconnect();
    this.emit('mainMenu', false);
    this.emit('enterGame');
  }

  openStash(): void {
    this.emit('ownItems', this.withIndexes());
    this.emit('stash', this.stash);
  }

  stashDeposit(id: number, count: number): void {
    this.move(this.ownItems, this.stash, this.ownItems[id], count);
    this.openStash();
  }

  stashWithdraw(id: number, count: number): void {
    const item = this.stash.find(i => i.id === id);
    this.move(this.stash, this.ownItems, item, count);
    this.openStash();
  }

  /** The first other player agrees to everything, and plays at random. */
  interact(targetId: number, kind: Interaction, value: number): void {
    const answer = (answerKind: Interaction, answerValue: number) =>
      setTimeout(
        () => this.emit('interaction', targetId, answerKind, answerValue),
        800,
      );
    if (kind === Interaction.ASK_TRADE || kind === Interaction.ASK_GAME) {
      answer(Interaction.ACCEPT, kind);
    } else if (kind === Interaction.MOVE) {
      answer(Interaction.MOVE, Math.floor(Math.random() * 3));
    }
  }

  private withIndexes(): StashItem[] {
    return this.ownItems.map((item, id) => ({ ...item, id }));
  }

  private move(
    from: StashItem[],
    to: StashItem[],
    item: StashItem | undefined,
    count: number,
  ): void {
    if (!item || item.missing) {
      this.emit('stashRefused');
      return;
    }
    const same = to.find(i => i.name === item.name);
    if (same) {
      same.count += count;
    } else {
      const id = Math.max(0, ...to.map(i => i.id)) + 1;
      to.push({ ...item, id, count, owner: this.playerName });
    }
    item.count -= count;
    if (item.count <= 0) {
      from.splice(from.indexOf(item), 1);
    }
  }

  uiReady(): void {}

  teleportToPlayer(playerId: number): void {
    if (this.connected) {
      const player = playerStore.query(getEntity(playerId));
      if (player) {
        console.log(
          `%cTELEPORT`,
          'background: #F09688; color: #fff; padding: 3px; font-size: 9px;',
          'Teleport to player',
          JSON.stringify(player.name),
          `(${player.id})`,
          'in',
          JSON.stringify(player.cellName),
        );
      }
    }
  }

  launchParty(): void {
    if (this.connected) {
      this.emit('partyCreated');
    }
  }

  createPartyInvite(playerId: number): void {
    playerStore.update(updateEntities(playerId, { invited: true }));
  }

  acceptPartyInvite(inviterId: number): void {
    this.emit('partyCreated');
    this.emit(
      'partyInfo',
      [
        ...playerStore
          .query(getAllEntities())
          .filter(p => p.isInGroup)
          .map(p => p.id),
      ],
      inviterId,
    );
  }

  kickPartyMember(playerId: number): void {
    playerStore.update(updateEntities(playerId, { isInGroup: false }));
    this.emit(
      'partyInfo',
      playerStore
        .query(getAllEntities())
        .filter(p => p.isInGroup)
        .map(p => p.id),
      this.localPlayerId,
    );
  }

  leaveParty(): void {
    if (this.connected) {
      this.emit('partyInfo', [], -1);
      this.emit('partyLeft');
    }
  }

  changePartyLeader(playerId: number): void {
    playerStore.update(updateEntities(playerId, { hasOwnParty: true }));
    this.emit(
      'partyInfo',
      [
        ...playerStore
          .query(getAllEntities())
          .filter(p => p.isInGroup)
          .map(p => p.id),
      ],
      playerId,
    );
  }

  initMock() {
    Object.keys((this as any)._events).forEach(e => {
      this.on(e, (...params) => {
        if (this.showEvents) {
          const eventName = e
            .replace(/(\G(?!^)|\b[a-zA-Z][a-z]*)([A-Z][a-z]*|\d+)/gm, `$1_$2`)
            .toUpperCase();
          console.log(
            `%cEVENT`,
            'background: #009688; color: #fff; padding: 3px; font-size: 9px;',
            `[${eventName}]`,
            ...params.map(v => JSON.stringify(v)),
          );
        }
      });
    });
    this.emit('init');
    this.emit('enterGame');
    this.emit('setVersion', this.version);
    this.emit('setName', this.playerName);

    fromEvent(window, 'keydown').subscribe((event: KeyboardEvent) => {
      if (event.ctrlKey && event.location === 2) {
        this.active = !this.active;
        this.emit(this.active ? 'activate' : 'deactivate');
        event.preventDefault();
        return;
      }
      switch (event.key) {
        case 'F2': {
          this.active = !this.active;
          this.emit(this.active ? 'activate' : 'deactivate');
          event.preventDefault();
          break;
        }
      }
    });
  }

  setMockVersion(version: string): void {
    this.version = version;
  }

  setMockPlayerName(name: string): void {
    this.playerName = name;
  }

  setShowEvents(show: boolean): void {
    this.showEvents = show;
  }

  addMockPlayer() {
    const newPlayerId = nextPlayerId++;
    const cities = [
      'Whiterun',
      'Dawnstar',
      'Falkreath',
      'Markarth',
      'Morthal',
      'Riften',
      'Solitude',
      'Windhelm',
    ];
    const newPlayer: MockPlayer = {
      name: 'Player ' + newPlayerId,
      id: newPlayerId,
      level: Math.floor(Math.random() * 100),
      health: Math.floor(Math.random() * 100),
      cellName: cities[Math.floor(Math.random() * cities.length)],
      hasOwnParty: false,
      isInGroup: false,
      invited: false,
      invitedLocalPlayer: false,
    };
    playerStore.update(addEntities(newPlayer));
    if (this.connected) {
      this.emit(
        'playerConnected',
        newPlayer.id,
        newPlayer.name,
        newPlayer.level,
        newPlayer.cellName,
      );
      this.emit('setPlayer3dLoaded', newPlayer.id, newPlayer.health);
    }
    // this.emit('setHealth', newPlayer.id, newPlayer.health);
    return newPlayer;
  }

  disconnectMockPlayer(playerId: number) {
    const mockPlayer = playerStore.query(getEntity(playerId));
    if (mockPlayer) {
      if (this.connected) {
        this.emit('playerDisconnected', mockPlayer.id, mockPlayer.name);
      }
      playerStore.update(deleteEntities(mockPlayer.id));
    }
  }

  accteptMockPlayerInvite(playerId: number) {
    playerStore.update(
      updateEntities(playerId, { invited: false, isInGroup: true }),
    );
    this.emit(
      'partyInfo',
      playerStore
        .query(getAllEntities())
        .filter(p => p.isInGroup)
        .map(p => p.id),
      this.localPlayerId,
    );
  }

  openPlayGuide(): void {
    window.open(
      'https://wiki.tiltedphoques.com/tilted-online/general-information/playguide',
      '_blank',
    );
  }

  showHudMessage(message: string): void {
    console.info(`HUD: ${message}`);
  }

  mockQuestUpdate() {
    this.emit('questUpdated');
  }

  inviteToPlayerMockParty(playerId: number) {
    playerStore.update(updateEntities(playerId, { invitedLocalPlayer: true }));
    this.emit('partyInviteReceived', playerId);
  }

  startPlayerMockParty(playerId: number) {
    playerStore.update(
      updateEntities(playerId, { hasOwnParty: true, isInGroup: true }),
    );
  }

  mockPlayerLeaveParty(playerId: number) {
    const player = playerStore.query(getEntity(playerId));

    playerStore.update(
      updateEntities(playerId, {
        hasOwnParty: false,
        invitedLocalPlayer: false,
        isInGroup: false,
      }),
    );
    if (this.connected) {
      if (player.isInGroup) {
        this.emit(
          'partyInfo',
          playerStore
            .query(getAllEntities())
            .filter(p => p.isInGroup)
            .map(p => p.id),
          this.localPlayerId,
        );
      } else if (player.hasOwnParty) {
        this.emit('partyInfo', [], -1);
      }
    }
  }

  updateMockDebugData() {
    const debugData = [
      Math.floor(Math.random() * 100),
      Math.floor(Math.random() * 100),
      Math.floor(Math.random() * 100),
      Math.floor((Math.random() / 4) * 100),
      Math.random() * 100,
      Math.random() * 100,
    ];
    this.emit('debugData', ...debugData);
    return debugData;
  }
}

export function mockSkyrimTogether() {
  (globalThis as any).skyrimtogether = new SkyrimtogetherMock();
}
