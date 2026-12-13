import { useState } from "react";
import { Button, SectionTitle } from "./ui";

export function TokenIds({ tokenIds }: { tokenIds: number[] }) {
  const [isCopied, setIsCopied] = useState(false);
  const formattedIds = `[${tokenIds.join(", ")}]`;

  const copyIds = async () => {
    await navigator.clipboard.writeText(formattedIds);
    setIsCopied(true);
    setTimeout(() => setIsCopied(false), 1500);
  };

  return (
    <div className="flex flex-col gap-1">
      <div className="flex items-center justify-between">
        <SectionTitle>Token IDs</SectionTitle>
        <Button className="px-2 py-0.5 text-xs" onClick={copyIds}>
          {isCopied ? "Copied" : "Copy"}
        </Button>
      </div>
      <code className="max-h-28 overflow-auto rounded-lg bg-zinc-100 p-2 font-mono text-xs wrap-anywhere dark:bg-zinc-800">
        {formattedIds}
      </code>
    </div>
  );
}
