# 0.28.9 - Ruth and ChatGPT

## One-time setup (about two minutes)
1. Get an API key from your OpenAI account (platform.openai.com > API keys). This is separate from a
   ChatGPT subscription, and it is billed per use. Setting a monthly spending limit there is wise.
2. Save the key where only you can read it. Either:
   - put it alone on one line in a file called `.moki64-openai-key` in your home folder, or
   - put it alone on one line in `build/openai.key` inside the MOKI64 folder, or
   - set the environment variable `OPENAI_API_KEY` before running `bash run.sh`.
3. Start MOKI 64 with `bash run.sh` as usual. The key stays on your computer; MOKI 64 never sees it.

If the key is missing Ruth says "No ChatGPT key yet" when you ask. Add it, then ask again: no restart needed.

## Using it
| Say | What happens |
|---|---|
| ask ChatGPT what the capital of France is | she asks, then reads and shows the answer |
| (any question she cannot answer) then "yes" | she offers to ask ChatGPT; yes sends it |
| remember that / keep that answer | adds the answer to her lexicon (C:\SYSTEM\LEXICON.TXT) |
| (do nothing) | the answer is forgotten; nothing is saved |

## Keeping the cost down
- Every question is sent as **"In 15 words or fewer: <your question>"**. To change it, set
  `MOKIE64_RUTH_AI_WORDS=10` (or 25...) before `bash run.sh`. Allowed range: 5 to 200.
- A token ceiling (8 per allowed word, plus 40) stops a long reply even if ChatGPT ignores the request.
- OpenAI charges by tokens (a token is roughly three-quarters of a word), for your question and the answer.
  Short questions and short answers cost very little. Check usage on the OpenAI site.
- The model is `gpt-4o-mini` unless you set `MOKIE64_RUTH_AI_MODEL=<name>`.
- Remembered answers cost nothing the next time.

## Privacy
Only the words of the question leave your computer. Nothing is sent while she takes dictation, and
she never sends a document. She says so the first time she asks after each start.

## Not tested against the real service
The sandbox cannot reach OpenAI. The helper was tested against a pretend server (right key sent, right
words, bad key, no network, empty answer). Please try one real question and tell me what she says.
