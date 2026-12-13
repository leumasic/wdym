import { useEffect, useState } from "react";
import type { ModelSource } from "./protocol";

export type Model = {
  key: string;
  displayName: string;
  source: ModelSource;
  startToken?: string;
  sourceUrl?: string;
  licenseName?: string;
  licenseUrl?: string;
};

type ManifestEntry = {
  name: string;
  displayName: string;
  file: string;
  startToken: string;
  sourceUrl: string;
  licenseName: string;
  licenseFile: string;
};

const getModelUrl = (file: string) => new URL(`models/${file}`, document.baseURI).href;

async function fetchPresetModels(): Promise<Model[]> {
  const response = await fetch(getModelUrl("models.json"));
  if (!response.ok) return [];

  const manifestEntries: ManifestEntry[] = await response.json();
  return manifestEntries.map((entry) => ({
    key: entry.name,
    displayName: entry.displayName,
    source: { url: getModelUrl(entry.file) },
    startToken: entry.startToken,
    sourceUrl: entry.sourceUrl,
    licenseName: entry.licenseName,
    licenseUrl: getModelUrl(entry.licenseFile),
  }));
}

export function usePresetModels(): Model[] | undefined {
  const [presetModels, setPresetModels] = useState<Model[]>();

  useEffect(() => {
    fetchPresetModels()
      .catch(() => [])
      .then(setPresetModels);
  }, []);

  return presetModels;
}

let openedFileCount = 0;

export async function createFileModel(file: File): Promise<Model> {
  return {
    key: `file:${openedFileCount++}`,
    displayName: file.name,
    source: { fileName: file.name, bytes: new Uint8Array(await file.arrayBuffer()) },
  };
}
