const TOKEN_COLOR_CLASSES = [
  "bg-amber-200/80 dark:bg-amber-400/25",
  "bg-sky-200/80 dark:bg-sky-400/25",
  "bg-emerald-200/80 dark:bg-emerald-400/25",
  "bg-rose-200/80 dark:bg-rose-400/25",
  "bg-violet-200/80 dark:bg-violet-400/25",
];

export const HOVERED_CLASS = "outline-2 outline-zinc-900 dark:outline-zinc-100";

export const getTokenColorClass = (segmentIndex: number) =>
  TOKEN_COLOR_CLASSES[segmentIndex % TOKEN_COLOR_CLASSES.length];
