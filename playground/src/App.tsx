import { useDeferredValue, useEffect, useState } from "react";
import { Header } from "./components/Header";
import { InputPanel } from "./components/InputPanel";
import { ModelColumn } from "./components/ModelColumn";
import { Button, CARD_CLASS } from "./components/ui";
import { createFileModel, type Model, usePresetModels } from "./lib/models";
import { SAMPLES } from "./lib/samples";
import { useTheme } from "./lib/theme";
import { readUrlState, writeUrlState } from "./lib/url-state";

const initialUrlState = readUrlState();

export function App() {
  const { isDark, toggleTheme } = useTheme();
  const presetModels = usePresetModels();
  const [fileModels, setFileModels] = useState<Model[]>([]);
  const [text, setText] = useState(initialUrlState.text ?? SAMPLES[0].text);
  const [modelKey, setModelKey] = useState(initialUrlState.modelKey);
  const [comparedModelKey, setComparedModelKey] = useState(initialUrlState.comparedModelKey);
  const [addStartToken, setAddStartToken] = useState(initialUrlState.addStartToken ?? true);
  const [matchMarkupTokens, setMatchMarkupTokens] = useState(
    initialUrlState.matchMarkupTokens ?? false,
  );
  const [isDraggingFile, setIsDraggingFile] = useState(false);
  const deferredText = useDeferredValue(text);

  const models = [...(presetModels ?? []), ...fileModels];
  const model = models.find((candidate) => candidate.key === modelKey) ?? models[0];
  const comparedModel = models.find((candidate) => candidate.key === comparedModelKey);

  useEffect(() => {
    writeUrlState({
      text: deferredText,
      modelKey,
      comparedModelKey,
      addStartToken,
      matchMarkupTokens,
    });
  }, [deferredText, modelKey, comparedModelKey, addStartToken, matchMarkupTokens]);

  const openFiles = async (files: FileList) => {
    const openedModels = await Promise.all(Array.from(files, createFileModel));
    if (openedModels.length === 0) return;

    setFileModels((currentModels) => [...currentModels, ...openedModels]);
    setModelKey(openedModels[0].key);
  };

  const compareWithNextModel = () => {
    const modelIndex = models.findIndex((candidate) => candidate.key === model.key);
    setComparedModelKey(models[(modelIndex + 1) % models.length].key);
  };

  const sharedColumnProperties = { models, text: deferredText, addStartToken, matchMarkupTokens };

  return (
    <div
      className="mx-auto flex min-h-screen max-w-6xl flex-col gap-4 px-4 py-6"
      onDragOver={(event) => {
        event.preventDefault();
        setIsDraggingFile(true);
      }}
      onDragLeave={(event) => {
        if (event.currentTarget === event.target) setIsDraggingFile(false);
      }}
      onDrop={(event) => {
        event.preventDefault();
        setIsDraggingFile(false);
        openFiles(event.dataTransfer.files);
      }}
    >
      <Header isDark={isDark} onToggleTheme={toggleTheme} />
      <InputPanel
        text={text}
        onTextChange={setText}
        addStartToken={addStartToken}
        onAddStartTokenChange={setAddStartToken}
        matchMarkupTokens={matchMarkupTokens}
        onMatchMarkupTokensChange={setMatchMarkupTokens}
        onOpenFiles={openFiles}
      />

      {presetModels === undefined ? (
        <p className="animate-pulse text-sm text-zinc-500">Loading models…</p>
      ) : model === undefined ? (
        <p className={`${CARD_CLASS} text-sm`}>
          No preset models were found. Open a tokenizer file (SentencePiece <code>.model</code>,
          Hugging Face <code>tokenizer.json</code> or <code>.wdym</code>), or drop one anywhere on
          the page.
        </p>
      ) : (
        <>
          {!comparedModel && models.length > 1 && (
            <Button className="self-end" onClick={compareWithNextModel}>
              + Compare with another model
            </Button>
          )}
          <div className={`grid items-start gap-4 ${comparedModel ? "lg:grid-cols-2" : ""}`}>
            <ModelColumn {...sharedColumnProperties} model={model} onSelectModel={setModelKey} />
            {comparedModel && (
              <ModelColumn
                {...sharedColumnProperties}
                model={comparedModel}
                onSelectModel={setComparedModelKey}
                onRemove={() => setComparedModelKey(undefined)}
              />
            )}
          </div>
        </>
      )}

      {isDraggingFile && (
        <div className="pointer-events-none fixed inset-4 flex items-center justify-center rounded-2xl border-4 border-dashed border-zinc-400 bg-white/70 text-lg font-semibold dark:bg-zinc-900/70">
          Drop a tokenizer file
        </div>
      )}
    </div>
  );
}
