import type { LoadedModel, WorkerMethods, WorkerRequest, WorkerResponse } from "./protocol";
import type { Model } from "./models";

const worker = new Worker(new URL("../tokenizer.worker.ts", import.meta.url), { type: "module" });
const callIdToPendingCall = new Map<
  number,
  { resolve: (result: unknown) => void; reject: (error: Error) => void }
>();
const modelKeyToLoadedModel = new Map<string, Promise<LoadedModel>>();
let nextCallId = 0;

worker.onmessage = ({ data }: MessageEvent<WorkerResponse>) => {
  const pendingCall = callIdToPendingCall.get(data.id);
  if (!pendingCall) return;

  callIdToPendingCall.delete(data.id);
  if ("error" in data) pendingCall.reject(new Error(data.error));
  else pendingCall.resolve(data.result);
};

export function callWorker<Method extends keyof WorkerMethods>(
  method: Method,
  ...methodArguments: Parameters<WorkerMethods[Method]>
): Promise<ReturnType<WorkerMethods[Method]>> {
  const id = nextCallId++;
  const request: WorkerRequest = { id, method, methodArguments };

  return new Promise((resolve, reject) => {
    callIdToPendingCall.set(id, { resolve: resolve as (result: unknown) => void, reject });
    worker.postMessage(request);
  });
}

export function loadModel(model: Model): Promise<LoadedModel> {
  let loadedModel = modelKeyToLoadedModel.get(model.key);
  if (!loadedModel) {
    loadedModel = callWorker("load", model.key, model.source, model.startToken);
    loadedModel.catch(() => modelKeyToLoadedModel.delete(model.key));
    modelKeyToLoadedModel.set(model.key, loadedModel);
  }

  return loadedModel;
}
