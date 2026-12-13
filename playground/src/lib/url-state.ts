export type UrlState = {
  text: string;
  modelKey: string | undefined;
  comparedModelKey: string | undefined;
  addStartToken: boolean;
  matchMarkupTokens: boolean;
};

export function readUrlState(): Partial<UrlState> {
  const parameters = new URLSearchParams(location.hash.slice(1));
  const readFlag = (name: string) =>
    parameters.has(name) ? parameters.get(name) === "1" : undefined;

  return {
    text: parameters.get("text") ?? undefined,
    modelKey: parameters.get("model") ?? undefined,
    comparedModelKey: parameters.get("compare") ?? undefined,
    addStartToken: readFlag("start"),
    matchMarkupTokens: readFlag("special"),
  };
}

export function writeUrlState(state: UrlState): void {
  const isShareable = (key: string | undefined) => key !== undefined && !key.startsWith("file:");

  const parameters = new URLSearchParams();
  if (isShareable(state.modelKey)) parameters.set("model", state.modelKey!);
  if (isShareable(state.comparedModelKey)) parameters.set("compare", state.comparedModelKey!);
  parameters.set("start", state.addStartToken ? "1" : "0");
  parameters.set("special", state.matchMarkupTokens ? "1" : "0");
  parameters.set("text", state.text);

  history.replaceState(null, "", `#${parameters}`);
}
