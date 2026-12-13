const strictDecoder = new TextDecoder("utf-8", { fatal: true });

export function getTokenText(bytes: Uint8Array): string | undefined {
  try {
    return strictDecoder.decode(bytes);
  } catch {
    return undefined;
  }
}

const getCodePointNotation = (character: string) =>
  `U+${character.codePointAt(0)!.toString(16).toUpperCase().padStart(4, "0")}`;

export function showWhitespace(text: string): string {
  const visibleText = text
    .replaceAll(" ", "·")
    .replaceAll("\n", "↵")
    .replaceAll("\r", "␍")
    .replaceAll("\t", "→")
    .replaceAll(/[\p{Cc}\p{Cf}]/gu, getCodePointNotation);

  return /^\p{M}+$/u.test(visibleText)
    ? Array.from(visibleText, getCodePointNotation).join(" ")
    : visibleText;
}

export function getTokenLabel(bytes: Uint8Array): string {
  const text = getTokenText(bytes);
  if (text !== undefined) return showWhitespace(text);

  return Array.from(
    bytes,
    (byte) => `<0x${byte.toString(16).toUpperCase().padStart(2, "0")}>`,
  ).join("");
}

export function getHexBytes(bytes: Uint8Array): string {
  return Array.from(bytes, (byte) => byte.toString(16).toUpperCase().padStart(2, "0")).join(" ");
}
