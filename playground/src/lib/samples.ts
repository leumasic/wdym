export const SAMPLES = [
  {
    name: "Prose",
    text: "Four score and seven years ago our fathers brought forth on this continent, a new nation, conceived in Liberty, and dedicated to the proposition that all men are created equal.",
  },
  {
    name: "Code",
    text: "function fibonacci(index: number): number {\n  let [fibonacciNumber, nextFibonacciNumber] = [0, 1];\n  for (let step = 0; step < index; step++) {\n    [fibonacciNumber, nextFibonacciNumber] = [nextFibonacciNumber, fibonacciNumber + nextFibonacciNumber];\n  }\n  return fibonacciNumber;\n}\n",
  },
  {
    name: "Languages",
    text: "Ich spreche Deutsch.\nЯ говорю по-русски.\n¿Me das un jugo de naranja, por favor?\nJ'ai un match de foot ce soir.\nPerché non andiamo a prendere un caffè insieme?\n中文比较难。",
  },
  { name: "Emoji", text: "Family 👨‍👩‍👧‍👦, thinking 🤔, thumbs 👍🏽 and sparkles ✨" },
  {
    name: "Numbers",
    text: "π = 3.14159265358979…\ne = 2.71828182845904…\nφ = 1.61803398874989…\n√2 = 1.41421356237309…\nc = 299,792,458 m/s\nN_A = 6.02214076 × 10²³ mol⁻¹",
  },
  { name: "Chat markup", text: "<s>[INST] What is a token? [/INST] A piece of text.</s>" },
];
