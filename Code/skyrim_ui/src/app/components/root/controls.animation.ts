import {
  animate,
  state,
  style,
  transition,
  trigger,
} from '@angular/animations';

export const controlsAnimation = trigger('controls', [
  state(
    'false',
    style({
      visibility: 'hidden',
      opacity: '0',
      transform: 'translateX(-2rem)',
    }),
  ),
  transition('false => true', animate('160ms ease-out')),
  transition('true => false', animate('120ms ease-in')),
]);
