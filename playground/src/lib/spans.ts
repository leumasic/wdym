const SPACE_BYTE = 0x20;

export type AlignableToken = {
  bytes: Uint8Array;
  isMarkup: boolean;
};

export type Span = {
  start: number;
  end: number;
};

export type Segment = Span & {
  tokenIndices: number[];
};

function hasBytesAt(textBytes: Uint8Array, bytes: Uint8Array, position: number): boolean {
  return bytes.every((byte, index) => textBytes[position + index] === byte);
}

export function alignTokens(textBytes: Uint8Array, tokens: AlignableToken[]): Span[] {
  let position = 0;

  return tokens.map(({ bytes, isMarkup }) => {
    if (isMarkup) {
      const start = position;
      if (hasBytesAt(textBytes, bytes, position)) position += bytes.length;
      return { start, end: position };
    }

    let start: number | undefined;
    for (const byte of bytes) {
      if (textBytes[position] === byte) {
        start ??= position;
        position += 1;
      } else if (byte !== SPACE_BYTE) {
        const foundPosition = textBytes.indexOf(byte, position);
        if (foundPosition >= 0) {
          start ??= foundPosition;
          position = foundPosition + 1;
        }
      }
    }

    return { start: start ?? position, end: position };
  });
}

export function groupByCharacters(textBytes: Uint8Array, spans: Span[]): Segment[] {
  const isCharacterBoundary = (position: number) =>
    position >= textBytes.length || (textBytes[position] & 0xc0) !== 0x80;
  const segments: Segment[] = [];
  let coveredEnd = 0;

  for (let index = 0; index < spans.length; ) {
    const { start } = spans[index];
    if (start > coveredEnd) segments.push({ start: coveredEnd, end: start, tokenIndices: [] });

    let { end } = spans[index];
    const tokenIndices = [index++];
    while (index < spans.length && !isCharacterBoundary(end)) {
      end = spans[index].end;
      tokenIndices.push(index++);
    }

    segments.push({ start, end, tokenIndices });
    coveredEnd = Math.max(coveredEnd, end);
  }

  if (coveredEnd < textBytes.length) {
    segments.push({ start: coveredEnd, end: textBytes.length, tokenIndices: [] });
  }

  return segments;
}
