import { useEffect, useState } from "react";
import type { Model } from "./models";
import type { Tokenization } from "./protocol";
import { callWorker, loadModel } from "./tokenizer-client";

export type TokenizationState = {
  modelKey: string;
  tokenization?: Tokenization;
  startToken?: string;
  error?: string;
};

export function useTokenization(
  model: Model,
  text: string,
  addStartToken: boolean,
  matchMarkupTokens: boolean,
): TokenizationState {
  const [state, setState] = useState<TokenizationState>({ modelKey: model.key });

  useEffect(() => {
    let isCurrent = true;

    loadModel(model)
      .then(async ({ startToken }) => {
        const tokenization = await callWorker("tokenize", model.key, text, {
          startToken: addStartToken ? startToken : undefined,
          matchMarkupTokens,
        });
        if (isCurrent) setState({ modelKey: model.key, tokenization, startToken });
      })
      .catch((error: Error) => {
        if (isCurrent) setState({ modelKey: model.key, error: error.message });
      });

    return () => {
      isCurrent = false;
    };
  }, [model, text, addStartToken, matchMarkupTokens]);

  return state.modelKey === model.key ? state : { modelKey: model.key };
}
