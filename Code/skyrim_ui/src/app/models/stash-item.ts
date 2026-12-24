export interface StashItem {
  /** Position in the inventory for own items, id on the server for stored ones. */
  id: number;
  name: string;
  /** The game's form type. */
  type: number;
  count: number;
  enchanted: boolean;
  /** Times it was improved at a workbench, 0 to 6. */
  quality: number;
  /** Missing for potions, the game works those out from their effects. */
  value?: number;
  weight?: number;
  /** Who stored it. */
  owner?: string;
  /** Comes from a mod this player doesn't have. */
  missing?: boolean;
}
