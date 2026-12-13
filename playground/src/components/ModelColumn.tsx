import { useMemo, useState } from "react";
import type { Model } from "../lib/models";
import type { Tokenization } from "../lib/protocol";
import { useTokenization } from "../lib/use-tokenization";
import { DecodePanel } from "./DecodePanel";
import { HighlightedText } from "./HighlightedText";
import { TokenChips } from "./TokenChips";
import { TokenDetails } from "./TokenDetails";
import { TokenIds } from "./TokenIds";
import { Button, CARD_CLASS } from "./ui";

function Statistic({ label, value }: { label: string; value: string }) {
  return (
    <div className="rounded-lg bg-zinc-100 px-3 py-2 dark:bg-zinc-800">
      <div className="text-lg font-semibold tabular-nums">{value}</div>
      <div className="text-xs text-zinc-500 dark:text-zinc-400">{label}</div>
    </div>
  );
}

function getTokenIndexToSegmentIndex({ tokens, segments }: Tokenization): number[] {
  const tokenIndexToSegmentIndex = new Array<number>(tokens.length).fill(0);
  segments.forEach((segment, segmentIndex) => {
    for (const tokenIndex of segment.tokenIndices)
      tokenIndexToSegmentIndex[tokenIndex] = segmentIndex;
  });

  return tokenIndexToSegmentIndex;
}

export function ModelColumn({
  model,
  models,
  onSelectModel,
  onRemove,
  text,
  addStartToken,
  matchMarkupTokens,
}: {
  model: Model;
  models: Model[];
  onSelectModel: (modelKey: string) => void;
  onRemove?: () => void;
  text: string;
  addStartToken: boolean;
  matchMarkupTokens: boolean;
}) {
  const { tokenization, startToken, error } = useTokenization(
    model,
    text,
    addStartToken,
    matchMarkupTokens,
  );
  const [hoveredTokenIndex, setHoveredTokenIndex] = useState<number>();
  const tokenIndexToSegmentIndex = useMemo(
    () => (tokenization ? getTokenIndexToSegmentIndex(tokenization) : []),
    [tokenization],
  );
  const hoveredSegmentIndex =
    hoveredTokenIndex === undefined ? undefined : tokenIndexToSegmentIndex[hoveredTokenIndex];
  const characterCount = useMemo(() => Array.from(text).length, [text]);
  const tokenIds = tokenization?.tokens.map((token) => token.id) ?? [];

  return (
    <section className={`${CARD_CLASS} flex min-w-0 flex-col gap-3`}>
      <div className="flex flex-wrap items-center gap-x-2 gap-y-1">
        <select
          className="cursor-pointer rounded-lg border border-zinc-200 bg-white px-2 py-1.5 text-base font-semibold sm:text-sm dark:border-zinc-700 dark:bg-zinc-900"
          value={model.key}
          onChange={(event) => onSelectModel(event.target.value)}
          aria-label="Model"
        >
          {models.map((option) => (
            <option key={option.key} value={option.key}>
              {option.displayName}
            </option>
          ))}
        </select>
        <div className="order-last flex w-full flex-wrap items-center gap-x-2 sm:order-none sm:w-auto">
          {model.sourceUrl && (
            <a
              className="text-xs whitespace-nowrap text-zinc-500 underline-offset-4 hover:underline"
              href={model.sourceUrl}
              target="_blank"
              rel="noreferrer"
            >
              source
            </a>
          )}
          {model.licenseUrl && (
            <a
              className="text-xs whitespace-nowrap text-zinc-500 underline-offset-4 hover:underline"
              href={model.licenseUrl}
              target="_blank"
              rel="noreferrer"
            >
              {model.licenseName}
            </a>
          )}
          {addStartToken && tokenization && startToken === undefined && (
            <span className="text-xs text-zinc-500">no start token</span>
          )}
        </div>
        {onRemove && (
          <Button className="ml-auto" onClick={onRemove} aria-label="Remove this model">
            ×
          </Button>
        )}
      </div>

      {error !== undefined ? (
        <p className="rounded-lg bg-red-50 p-3 text-sm text-red-700 dark:bg-red-950 dark:text-red-300">
          {error}
        </p>
      ) : !tokenization ? (
        <p className="animate-pulse p-3 text-sm text-zinc-500">Loading {model.displayName}…</p>
      ) : (
        <>
          <div className="grid grid-cols-3 gap-2">
            <Statistic label="tokens" value={tokenization.tokens.length.toLocaleString()} />
            <Statistic label="characters" value={characterCount.toLocaleString()} />
            <Statistic
              label="characters per token"
              value={
                tokenization.tokens.length === 0
                  ? "–"
                  : (characterCount / tokenization.tokens.length).toFixed(2)
              }
            />
          </div>
          <HighlightedText
            tokenization={tokenization}
            hoveredSegmentIndex={hoveredSegmentIndex}
            onHoverToken={setHoveredTokenIndex}
          />
          <TokenDetails tokenization={tokenization} segmentIndex={hoveredSegmentIndex} />
          <TokenChips
            tokenization={tokenization}
            tokenIndexToSegmentIndex={tokenIndexToSegmentIndex}
            hoveredSegmentIndex={hoveredSegmentIndex}
            onHoverToken={setHoveredTokenIndex}
          />
          <TokenIds tokenIds={tokenIds} />
          <DecodePanel modelKey={model.key} tokenIds={tokenIds} />
        </>
      )}
    </section>
  );
}
