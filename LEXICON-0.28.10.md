# 0.28.10 - Ruth's lexicon: say, define, joke, and now do

Open it by telling Ruth "open your lexicon" (file: C:\SYSTEM\LEXICON.TXT). Edit, press Ctrl+S, and she uses it at once.
Keep the file plain text (no bold or font changes). Lines starting with # are ignored.

| Line | What it does |
|---|---|
| `say: what's the wifi password | On the fridge.` | when you ask that, she answers that |
| `define: serendipity | Finding something good by happy accident.` | "define serendipity" |
| `joke: Why did the scarecrow win an award? He was outstanding in his field.` | adds a joke |
| `do: print my letter | print it` | when you say "print my letter", she does "print it" |
| `do: finish up | save it; print it` | several steps, in order, separated by ; |
| `do: swap names | replace all Smith with Jones` | any Wordsmith or Bookkeeper command she knows |

Rules for `do:`
- What follows the bar is exactly what you would say to her. If it works when you say it, it works here.
- Up to 6 steps. A step cannot be another `do:` line.
- It runs only when you are not dictating.
- She says "Doing that for you" first, then each step answers as usual.

Matching: she looks for the same main words, so small differences do not matter ("what is the Wi-Fi
password" matches "what's the wifi password"). Different words do ("where are your glasses" is not
"where are my glasses").
