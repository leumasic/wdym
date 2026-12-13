import { useState } from "react";

export function useTheme() {
  const [isDark, setIsDark] = useState(() => document.documentElement.classList.contains("dark"));

  const toggleTheme = () => {
    const isDarkNext = !isDark;
    setIsDark(isDarkNext);
    document.documentElement.classList.toggle("dark", isDarkNext);
    try {
      localStorage.setItem("theme", isDarkNext ? "dark" : "light");
    } catch {}
  };

  return { isDark, toggleTheme };
}
