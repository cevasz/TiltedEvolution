/** No I, L, O or U, those are easy to mistake when reading a code out loud. */
const ALPHABET = '0123456789ABCDEFGHJKMNPQRSTVWXYZ';

/** A prime, so that a single wrong character hardly ever goes unnoticed. */
const checksum = (value: number): number => value % 251;

/** Turns an IPv4 address into a short code that's easy to share. Anything else is returned as is. */
export function toFriendCode(address: string): string {
  const bytes = address.split('.').map(Number);
  if (bytes.length !== 4 || bytes.some(b => !(b >= 0 && b <= 255))) {
    return address;
  }

  const ip = bytes.reduce((value, byte) => value * 256 + byte, 0);
  let rest = ip * 256 + checksum(ip);
  let code = '';
  for (let i = 0; i < 8; ++i) {
    code = ALPHABET[rest % 32] + code;
    rest = Math.floor(rest / 32);
  }
  return `${code.slice(0, 4)}-${code.slice(4)}`;
}

/** The address behind a friend's code, or null when it isn't one or has a typo. */
export function fromFriendCode(code: string): string | null {
  const digits = [...code.toUpperCase().replace(/[\s-]/g, '')].map(c =>
    ALPHABET.indexOf(c.replace('O', '0').replace(/[IL]/, '1')),
  );
  if (digits.length !== 8 || digits.includes(-1)) {
    return null;
  }

  const value = digits.reduce((sum, digit) => sum * 32 + digit, 0);
  const ip = Math.floor(value / 256);
  return value % 256 === checksum(ip)
    ? [24, 16, 8, 0].map(shift => (ip >>> shift) & 255).join('.')
    : null;
}
