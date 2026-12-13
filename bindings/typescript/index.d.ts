import type {
  BytePairEncodingDecodeOptions,
  BytePairEncodingEncodeOptions,
  BytePairEncodingSettings,
  BytePairEncodingTrainOptions,
  MarkupToken,
  NormalizationSettings,
  SentencePieceImportOptions,
} from "./interfaces.js";

export type * from "./interfaces.js";

export interface BytePairEncodingTrainArguments extends BytePairEncodingTrainOptions {
  sentenceIterator: Iterable<string>;
  settings?: BytePairEncodingSettings;
  normalization?: NormalizationSettings;
}

export class BytePairEncoding {
  private constructor();

  static train(options: BytePairEncodingTrainArguments): Promise<BytePairEncoding>;
  static fromBytes(bytes: Uint8Array): BytePairEncoding;
  static fromSentencePiece(bytes: Uint8Array, options?: SentencePieceImportOptions): BytePairEncoding;
  static fromHuggingFace(bytes: Uint8Array): BytePairEncoding;

  toBytes(): Uint8Array;
  normalize(text: string): string;
  encode(text: string, options?: BytePairEncodingEncodeOptions): Uint32Array;
  encodeParts(parts: (string | MarkupToken)[], options?: BytePairEncodingEncodeOptions): Uint32Array;
  decode(tokenIds: Uint32Array | number[], options?: BytePairEncodingDecodeOptions): string;
  decodeParts(
    tokenIds: Uint32Array | number[],
    options?: BytePairEncodingDecodeOptions,
  ): (string | MarkupToken)[];
  tokenToId(token: string | Uint8Array): number | undefined;
  markupTokenToId(token: string): number | undefined;
  idToToken(tokenId: number): Uint8Array | undefined;

  delete(): void;
  [Symbol.dispose](): void;
}

export type NormalizationStep = import("./interfaces.js").NormalizationStep;

export const NormalizationStep: {
  getNfd(): NormalizationStep;
  getNfc(): NormalizationStep;
  getNfkd(): NormalizationStep;
  getNfkc(): NormalizationStep;
  getLowercase(): NormalizationStep;
  getNonspacingMarkRemoval(): NormalizationStep;
};
