import type { BytePairEncoding } from "@leumasic/wdym";
import { getTokenText } from "./lib/format";
import type {
  ModelSource,
  Token,
  WorkerMethods,
  WorkerRequest,
  WorkerResponse,
} from "./lib/protocol";
import { alignTokens, groupByCharacters } from "./lib/spans";

const START_TOKEN_CANDIDATES = ["<s>", "<bos>", "<|begin_of_text|>", "<|startoftext|>"];

const wdymModule = import("@leumasic/wdym");
const modelKeyToTokenizer = new Map<string, BytePairEncoding>();
const workerScope = self as unknown as Worker;

async function createTokenizer(source: ModelSource): Promise<BytePairEncoding> {
  const { BytePairEncoding } = await wdymModule;

  if ("url" in source) {
    const response = await fetch(source.url);
    if (!response.ok) throw new Error(`Couldn't download the model (HTTP ${response.status})`);
    return BytePairEncoding.fromBytes(new Uint8Array(await response.arrayBuffer()));
  }

  const { fileName, bytes } = source;
  if (fileName.endsWith(".wdym")) return BytePairEncoding.fromBytes(bytes);
  if (fileName.endsWith(".json")) return BytePairEncoding.fromHuggingFace(bytes);
  return BytePairEncoding.fromSentencePiece(bytes);
}

function getLoadedTokenizer(key: string): BytePairEncoding {
  const tokenizer = modelKeyToTokenizer.get(key);
  if (!tokenizer) throw new Error("The model isn't loaded");
  return tokenizer;
}

function getToken(tokenizer: BytePairEncoding, id: number): Token {
  const bytes = tokenizer.idToToken(id)!;
  const text = getTokenText(bytes);
  return { id, bytes, isMarkup: text !== undefined && tokenizer.markupTokenToId(text) === id };
}

type WorkerImplementation = {
  [Method in keyof WorkerMethods]: (
    ...methodArguments: Parameters<WorkerMethods[Method]>
  ) => Promise<ReturnType<WorkerMethods[Method]>>;
};

const workerImplementation: WorkerImplementation = {
  async load(key, source, preferredStartToken) {
    const tokenizer = await createTokenizer(source);
    modelKeyToTokenizer.get(key)?.delete();
    modelKeyToTokenizer.set(key, tokenizer);

    const startTokenCandidates = [preferredStartToken, ...START_TOKEN_CANDIDATES];
    return {
      startToken: startTokenCandidates.find(
        (startTokenCandidate) =>
          startTokenCandidate !== undefined &&
          tokenizer.markupTokenToId(startTokenCandidate) !== undefined,
      ),
    };
  },

  async tokenize(key, text, { startToken, matchMarkupTokens }) {
    const tokenizer = getLoadedTokenizer(key);
    const encodedIds = tokenizer.encode(text, { matchMarkupTokensInText: matchMarkupTokens });
    const textBytes = new TextEncoder().encode(tokenizer.normalize(text));

    const tokens = Array.from(encodedIds, (id) => getToken(tokenizer, id));
    const spans = alignTokens(textBytes, tokens);
    if (startToken !== undefined) {
      tokens.unshift(getToken(tokenizer, tokenizer.markupTokenToId(startToken)!));
      spans.unshift({ start: 0, end: 0 });
    }

    return { tokens, textBytes, segments: groupByCharacters(textBytes, spans) };
  },

  async decode(key, tokenIds) {
    const tokenizer = getLoadedTokenizer(key);
    const unknownId = tokenIds.find((id) => tokenizer.idToToken(id) === undefined);
    if (unknownId !== undefined) throw new Error(`ID ${unknownId} isn't a token of this model`);

    return tokenizer.decode(tokenIds);
  },
};

workerScope.onmessage = async ({
  data: { id, method, methodArguments },
}: MessageEvent<WorkerRequest>) => {
  let response: WorkerResponse;
  try {
    const implementation = workerImplementation[method] as (
      ...methodArguments: unknown[]
    ) => Promise<unknown>;
    response = { id, result: await implementation(...methodArguments) };
  } catch (error) {
    response = { id, error: error instanceof Error ? error.message : String(error) };
  }

  workerScope.postMessage(response);
};
