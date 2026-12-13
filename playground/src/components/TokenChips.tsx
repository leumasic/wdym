import { getTokenLabel } from "../lib/format";
import type { Tokenization } from "../lib/protocol";
import { getTokenColorClass, HOVERED_CLASS } from "./token-colors";

const MAX_SHOWN_TOKEN_COUNT = 2000;

export function TokenChips({
  tokenization: { tokens },
  tokenIndexToSegmentIndex,
  hoveredSegmentIndex,
  onHoverToken,
}: {
  tokenization: Tokenization;
  tokenIndexToSegmentIndex: number[];
  hoveredSegmentIndex: number | undefined;
  onHoverToken: (tokenIndex: number | undefined) => void;
}) {
  return (
    <ul
      className="flex max-h-64 flex-wrap gap-1 overflow-auto p-0.5"
      onPointerLeave={() => onHoverToken(undefined)}
    >
      {tokens.slice(0, MAX_SHOWN_TOKEN_COUNT).map((token, tokenIndex) => {
        const segmentIndex = tokenIndexToSegmentIndex[tokenIndex];
        return (
          <li
            key={tokenIndex}
            className={`flex items-baseline gap-1 rounded-md px-1.5 py-0.5 font-mono text-xs ${getTokenColorClass(segmentIndex)} ${
              token.isMarkup ? "border border-dashed border-zinc-500" : ""
            } ${segmentIndex === hoveredSegmentIndex ? HOVERED_CLASS : ""}`}
            onPointerEnter={() => onHoverToken(tokenIndex)}
            onClick={() => onHoverToken(tokenIndex)}
          >
            <span>{getTokenLabel(token.bytes)}</span>
            <span className="text-[0.65rem] text-zinc-500 dark:text-zinc-400">{token.id}</span>
          </li>
        );
      })}
      {tokens.length > MAX_SHOWN_TOKEN_COUNT && (
        <li className="px-1.5 py-0.5 text-xs text-zinc-500">
          and {(tokens.length - MAX_SHOWN_TOKEN_COUNT).toLocaleString()} more tokens
        </li>
      )}
    </ul>
  );
}
