import { useEffect, useState } from "react";
import { callWorker } from "../lib/tokenizer-client";
import { Button } from "./ui";

export function DecodePanel({ modelKey, tokenIds }: { modelKey: string; tokenIds: number[] }) {
  const [tokenIdText, setTokenIdText] = useState("");
  const [decodeResult, setDecodeResult] = useState<{ text?: string; error?: string }>({});

  useEffect(() => {
    const enteredTokenIds = tokenIdText.match(/\d+/g)?.map(Number) ?? [];
    if (enteredTokenIds.length === 0) {
      setDecodeResult({});
      return;
    }

    let isCurrent = true;
    callWorker("decode", modelKey, enteredTokenIds)
      .then((text) => isCurrent && setDecodeResult({ text }))
      .catch((error: Error) => isCurrent && setDecodeResult({ error: error.message }));

    return () => {
      isCurrent = false;
    };
  }, [modelKey, tokenIdText]);

  return (
    <details className="group">
      <summary className="cursor-pointer text-xs font-semibold tracking-wide text-zinc-500 uppercase dark:text-zinc-400">
        Decode token IDs
      </summary>
      <div className="mt-2 flex flex-col gap-2">
        <textarea
          className="min-h-16 w-full rounded-lg border border-zinc-200 bg-zinc-50 p-2 font-mono text-base outline-none sm:text-xs focus:border-zinc-400 dark:border-zinc-700 dark:bg-zinc-950"
          value={tokenIdText}
          onChange={(event) => setTokenIdText(event.target.value)}
          placeholder="15043, 3186"
          aria-label="Token IDs to decode"
        />
        <Button
          className="self-start px-2 py-0.5 text-xs"
          onClick={() => setTokenIdText(tokenIds.join(", "))}
        >
          Use the IDs above
        </Button>
        {decodeResult.error !== undefined && (
          <p className="text-xs text-red-600">{decodeResult.error}</p>
        )}
        {decodeResult.text !== undefined && (
          <pre className="max-h-48 overflow-auto rounded-lg bg-zinc-100 p-2 font-mono text-xs wrap-anywhere whitespace-pre-wrap dark:bg-zinc-800">
            {decodeResult.text}
          </pre>
        )}
      </div>
    </details>
  );
}
