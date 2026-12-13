import { getHexBytes, getTokenLabel } from "../lib/format";
import type { Tokenization } from "../lib/protocol";

export function TokenDetails({
  tokenization: { tokens, segments },
  segmentIndex,
}: {
  tokenization: Tokenization;
  segmentIndex: number | undefined;
}) {
  const tokenIndices = segmentIndex === undefined ? [] : segments[segmentIndex].tokenIndices;

  return (
    <div className="min-h-10 rounded-lg bg-zinc-100 px-3 py-2 font-mono text-xs dark:bg-zinc-800">
      {tokenIndices.length === 0 ? (
        <span className="text-zinc-500 dark:text-zinc-400">
          Hover or tap a token to see its ID and bytes
        </span>
      ) : (
        tokenIndices.map((tokenIndex) => {
          const token = tokens[tokenIndex];
          return (
            <div key={tokenIndex} className="flex flex-wrap gap-x-3">
              <span>token {tokenIndex + 1}</span>
              <span className="font-semibold">ID {token.id}</span>
              <span>“{getTokenLabel(token.bytes)}”</span>
              <span className="text-zinc-500 dark:text-zinc-400">
                bytes {getHexBytes(token.bytes)}
              </span>
              {token.isMarkup && <span className="text-zinc-500">special</span>}
            </div>
          );
        })
      )}
    </div>
  );
}
