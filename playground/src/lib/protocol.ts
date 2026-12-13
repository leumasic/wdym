import type { Segment } from "./spans";

export type ModelSource = { url: string } | { fileName: string; bytes: Uint8Array };

export type LoadedModel = {
  startToken: string | undefined;
};

export type TokenizeOptions = {
  startToken: string | undefined;
  matchMarkupTokens: boolean;
};

export type Token = {
  id: number;
  bytes: Uint8Array;
  isMarkup: boolean;
};

export type Tokenization = {
  tokens: Token[];
  textBytes: Uint8Array;
  segments: Segment[];
};

export type WorkerMethods = {
  load: (key: string, source: ModelSource, preferredStartToken: string | undefined) => LoadedModel;
  tokenize: (key: string, text: string, options: TokenizeOptions) => Tokenization;
  decode: (key: string, tokenIds: number[]) => string;
};

export type WorkerRequest = {
  id: number;
  method: keyof WorkerMethods;
  methodArguments: unknown[];
};

export type WorkerResponse = { id: number } & ({ result: unknown } | { error: string });
