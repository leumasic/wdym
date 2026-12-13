import { Button } from "./ui";

export function Header({ isDark, onToggleTheme }: { isDark: boolean; onToggleTheme: () => void }) {
  return (
    <header className="flex flex-wrap items-end justify-between gap-4">
      <div>
        <h1 className="text-2xl font-bold tracking-tight">wdym tokenizer playground</h1>
        <p className="text-sm text-zinc-600 dark:text-zinc-400">
          See how popular language models split text into tokens with{" "}
          <a
            className="underline underline-offset-4"
            href="https://www.npmjs.com/package/@leumasic/wdym"
          >
            @leumasic/wdym
          </a>
          .
        </p>
      </div>
      <div className="flex items-center gap-2">
        <a
          className="text-sm text-zinc-600 underline-offset-4 hover:underline dark:text-zinc-400"
          href="https://github.com/leumasic/wdym"
        >
          GitHub
        </a>
        <Button onClick={onToggleTheme}>{isDark ? "Light mode" : "Dark mode"}</Button>
      </div>
    </header>
  );
}
