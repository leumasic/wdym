import { useRef, useState } from "react";
import { SAMPLES } from "../lib/samples";
import { Button, CARD_CLASS, Toggle } from "./ui";

export type InputPanelProperties = {
  text: string;
  onTextChange: (text: string) => void;
  addStartToken: boolean;
  onAddStartTokenChange: (addStartToken: boolean) => void;
  matchMarkupTokens: boolean;
  onMatchMarkupTokensChange: (matchMarkupTokens: boolean) => void;
  onOpenFiles: (files: FileList) => void;
};

export function InputPanel({
  text,
  onTextChange,
  addStartToken,
  onAddStartTokenChange,
  matchMarkupTokens,
  onMatchMarkupTokensChange,
  onOpenFiles,
}: InputPanelProperties) {
  const fileInputRef = useRef<HTMLInputElement>(null);
  const [isLinkCopied, setIsLinkCopied] = useState(false);

  const copyLink = async () => {
    await navigator.clipboard.writeText(location.href);
    setIsLinkCopied(true);
    setTimeout(() => setIsLinkCopied(false), 1500);
  };

  return (
    <section className={`${CARD_CLASS} flex flex-col gap-3`}>
      <div className="flex flex-wrap items-center gap-2">
        <span className="text-sm text-zinc-500 dark:text-zinc-400">Samples</span>
        {SAMPLES.map((sample) => (
          <Button key={sample.name} onClick={() => onTextChange(sample.text)}>
            {sample.name}
          </Button>
        ))}
      </div>

      <textarea
        className="min-h-32 w-full resize-y rounded-lg border border-zinc-200 bg-zinc-50 p-3 font-mono text-base outline-none sm:text-sm focus:border-zinc-400 dark:border-zinc-700 dark:bg-zinc-950 dark:focus:border-zinc-500"
        value={text}
        onChange={(event) => onTextChange(event.target.value)}
        placeholder="Type or paste text…"
        aria-label="Text to tokenize"
        dir="auto"
        spellCheck={false}
      />

      <div className="flex flex-wrap items-center justify-between gap-3">
        <div className="flex flex-wrap gap-4">
          <Toggle isChecked={addStartToken} onChange={onAddStartTokenChange}>
            Add start token
          </Toggle>
          <Toggle isChecked={matchMarkupTokens} onChange={onMatchMarkupTokensChange}>
            Match special tokens in text
          </Toggle>
        </div>

        <div className="flex gap-2">
          <Button onClick={copyLink}>{isLinkCopied ? "Link copied" : "Copy link"}</Button>
          <Button onClick={() => fileInputRef.current?.click()}>Open tokenizer file…</Button>
          <input
            ref={fileInputRef}
            type="file"
            className="hidden"
            accept=".wdym,.model,.json"
            onChange={(event) => {
              if (event.target.files) onOpenFiles(event.target.files);
              event.target.value = "";
            }}
          />
        </div>
      </div>
    </section>
  );
}
