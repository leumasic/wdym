import { getTokenLabel } from "../lib/format";
import type { Tokenization } from "../lib/protocol";
import { getTokenColorClass, HOVERED_CLASS } from "./token-colors";

const decoder = new TextDecoder();

const showLineBreaks = (text: string) => text.replaceAll("\n", "↵\n").replaceAll("\t", "→\t");

export function HighlightedText({
  tokenization: { tokens, textBytes, segments },
  hoveredSegmentIndex,
  onHoverToken,
}: {
  tokenization: Tokenization;
  hoveredSegmentIndex: number | undefined;
  onHoverToken: (tokenIndex: number | undefined) => void;
}) {
  return (
    <div
      className="max-h-96 min-h-16 overflow-auto rounded-lg border border-zinc-200 p-3 font-mono text-sm leading-7 wrap-anywhere whitespace-pre-wrap dark:border-zinc-700"
      dir="auto"
      onPointerLeave={() => onHoverToken(undefined)}
    >
      {segments.map((segment, segmentIndex) => {
        const segmentText = decoder.decode(textBytes.subarray(segment.start, segment.end));
        const [firstTokenIndex] = segment.tokenIndices;

        if (firstTokenIndex === undefined) {
          return (
            <span key={segmentIndex} className="text-zinc-400">
              {showLineBreaks(segmentText)}
            </span>
          );
        }

        const className = `rounded-sm ${getTokenColorClass(segmentIndex)} ${
          segmentIndex === hoveredSegmentIndex ? HOVERED_CLASS : ""
        }`;
        const hoverToken = () => onHoverToken(firstTokenIndex);

        if (segmentText === "") {
          return (
            <span
              key={segmentIndex}
              className={`${className} mx-px px-1 text-xs text-zinc-600 dark:text-zinc-300`}
              onPointerEnter={hoverToken}
              onClick={hoverToken}
            >
              {segment.tokenIndices.map((index) => getTokenLabel(tokens[index].bytes)).join("")}
            </span>
          );
        }

        return (
          <span
            key={segmentIndex}
            className={className}
            onPointerEnter={hoverToken}
            onClick={hoverToken}
          >
            {showLineBreaks(segmentText)}
            {segment.tokenIndices.length > 1 && (
              <sup className="text-[0.65rem] text-zinc-500 dark:text-zinc-400">
                {segment.tokenIndices.length}
              </sup>
            )}
          </span>
        );
      })}
    </div>
  );
}
