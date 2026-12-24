# Ruth (MOKI 64 0.27.0)

Ruth is MOKI 64's assistant. She takes letters, finds your documents by the day you wrote them,
opens programs and files, does sums, keeps reminders and notes, searches the web and backs up
your documents to drive B:.

She is named for Ruth, the friend who designed the MOKI 64 logo.

## Talking to Ruth

| How | What to do |
|---|---|
| Her window | Press **Ctrl+Space**, click **Ruth** on the taskbar, or choose Ruth in the start menu. Type and press Enter. Up arrow brings back what you said before. |
| Your voice | Start MOKI 64 with `bash run.sh` and say **"Ruth"** and what you need: "Ruth, take a letter." Saying just "Ruth" makes her listen for the next sentence. (Setup below.) |
| The Console | `RUTH WHAT TIME IS IT`, `RUTH FIND DOCUMENTS CREATED ON NOVEMBER 3`. In the full-screen console she answers what needs no window. |

Say **"help"** and she lists what she can do.

## The Voice button

The button at the top right of Ruth's window shows whether she is listening and speaking:
green **VOICE ON** (its light brightens while she listens to you) or grey **VOICE OFF**. Click it
to switch: it sinks in while you hold the mouse button and switches when you let go. To change
your mind, slide off it before letting go. **Ctrl+M** in her window, or typing "voice off" /
"voice on" ("mute" / "unmute"), does the same. With the voice off she ignores the microphone
and stays silent; typing still works. She always starts with the voice on, and says hello
(in Amy's voice when Amy is set up) when MOKI 64 starts, so you know she is listening.

## Her settings (Control Panel > Ruth)

Open the Control Panel and choose **Ruth** (or tell her "open your settings"):

- **Listen and speak** – the same as the Voice button.
- **Wait for "Ruth" before acting** – on (the default): only sentences that start with "Ruth"
  are for her. Off: she acts on everything she hears (best when you are alone in the room).
- **How fast she speaks** – Relaxed, Normal, Brisk (the default) or Quick.
- **How long she waits for you to finish** – Short (0.35 s), Normal (0.5 s), Long (0.8 s) or
  Longer (1.2 s) of silence ends a sentence. Short makes her answer sooner; choose Long if she
  cuts you off. While she takes dictation she waits 0.4 s longer.
- **Your name** – she signs letters and memos with it. "My name is Joe Smith" or "sign it Joe"
  sets it too.
- **Your return address** – two lines that go at the top of every letter, above the date.

She remembers all of this, the Voice button and your reminders in `C:\SYSTEM\RUTH.TXT`.
Reminders that came due while MOKI 64 was off pop up when the desktop starts ("Missed while MOKI
64 was off: ..."). Searches and backups leave out `C:\SYSTEM`.

## Speed

The voice helper is tuned to answer quickly: a half-second pause ends a sentence, the speech
model is warmed up at start (so her first answer is as quick as the rest), she starts speaking
after her first sentence is ready, a short chime (instead of "Yes?") says she is listening, and
she speaks a little briskly. The terminal running `run.sh` shows how long each sentence took
to understand, for example `heard "what time is it" in 0.41 s`.
`python3 scripts/ruth_helper.py check` asks you to talk for 3 seconds and times it. Over about
1.5 seconds, try a smaller model: `MOKIE64_RUTH_WHISPER_MODEL=tiny.en bash run.sh`.

## What you can say

**Letters and dictation**

- "Take a letter" / "take a letter to John Smith" – opens Wordsmith with today's date (and
  "Dear John Smith,") and starts taking dictation. "Take a memo to the board" starts a memo.
- While she takes dictation, everything you say is typed into the letter. Say:
  - "comma", "period", "question mark", "exclamation point", "colon", "open quote" /
    "close quote", "dash" for punctuation (a speech recogniser usually adds it by itself too)
  - "new paragraph", "new line"
  - "scratch that" takes out the last thing she typed
  - "sign it Joe" adds "Sincerely," and your name (she remembers it)
  - "that's all" (or "stop dictation") when you are done
- "Save it as Smith letter" saves to `C:\DOCS\TUEY\Smith Letter.TUI`. "Save it on drive B"
  saves to B:. "Save it" saves again under the same name.
- "Print it", "read it back" (aloud, with the voice helper).
- "Take dictation" types into the document that is already open.

**Finding documents**

- "Show the documents I created on November 3rd"
- "What did I work on last week?" / "find files from Friday" / "find spreadsheets changed since November 1"
- "Find documents from the past 7 days" / "created in October" / "between November 1 and November 10"
- "Find letters that mention the water bill" (she reads the files) / "find documents named budget"
- "... on drive B" looks only at B:
- Then "open number 2" (or click it), "open the last one", "open my last letter".

Dates she understands: today, yesterday, a day name (Monday, last Monday), November 3,
Nov 3rd 2025, the 3rd, 11/3, 11/3/2026, 2026-11-03, this week, last week, this month,
last month, in October, 3 days ago, the past 2 weeks, since / before / after a date,
between two dates. A month and day with no year means the last one that has happened.

**Programs, files and the web**

- "Open the calculator" / "start Wordsmith" / "open the control panel" / "close Bookkeeper"
- "Open budget" (a file or folder by name, on C: or B:) / "open drive B"
- "Search the web for apple pie recipes" (through FrogFind) / "go to wikipedia.org"
- "Find my printer" / "scan the network"

**Everyday things**

- "What time is it?" / "what's the date?"
- "What's 15 percent of 80?" / "12 times 7" / "square root of 144" / "3 squared plus 4 squared"
- "Remind me in 10 minutes to call Bob" / "remind me at 3 pm to call the doctor" /
  "remind me tomorrow at 9 am to mail the letter" / "set a timer for 5 minutes" /
  "what are my reminders?" / "cancel my reminders". A reminder pops up on the desktop (and is
  spoken).
- "Make a note that the furnace filter was changed" – added, with the date and time, to
  `C:\DOCS\NOTES.TXT`. "Show my notes" opens it.
- "Open your settings", "my name is Joe Smith"
- "Back up my documents to drive B" – copies every Wordsmith document and text file on C: into
  a dated folder such as `B:\Backup 2026-11-22`. "Copy budget.bks to drive B" copies one file.
- "How much space is left?"

**Conversions**

- "Convert 5 miles to kilometers", "10 km in miles", "how many ounces in a pound?",
  "how many tablespoons are in 2 cups?", "72 fahrenheit in celsius", "60 mph in kilometers per hour"
- Lengths (mm, cm, m, km, inches, feet, yards, miles), weights (mg, g, kg, ounces, pounds, stone,
  tons), kitchen and liquid measures (teaspoons, tablespoons, fluid ounces, cups, pints, quarts,
  gallons, ml, liters), temperatures (Fahrenheit, Celsius, kelvin) and speeds (mph, km/h).

**Days, dates and holidays**

- "How many days until Christmas?" / "until July 4th?" / "until Friday?"
- "What day is Thanksgiving?" / "when is Easter?" / "what day of the week is December 25?" /
  "what day was July 4?"
- "What's the date in 3 weeks?" / "what was the date 10 days ago?" / "2 months from now"
- "How long until 5 pm?" / "how long until noon?"
- She knows Christmas (and Christmas Eve), New Year's Day and Eve, Valentine's Day,
  St. Patrick's Day, Easter, Mother's Day, Memorial Day, Father's Day, Independence Day, Labor Day,
  Halloween, Veterans Day, Thanksgiving, Martin Luther King Jr. Day, Presidents' Day and
  Groundhog Day.

**Money**

- "What's a 20 percent tip on 45 dollars?" (no percentage: 20) / "split 120 dollars 4 ways" /
  "split 90 between 3 people"

**Writing help**

- "How many words are in my letter?"
- "Insert today's date", "insert the time", "insert my name", "insert my address" – also while
  she takes dictation ("the meeting is on ... insert today's date ... period").

**Just for fun, and facts**

- "Tell me a joke" (and another), "flip a coin", "roll a die", "roll the dice", "roll three dice",
  "pick a number between 1 and 100"
- "What's my name?", "what's my address?", "what version is this?", "what's my IP address?"
- "Define serendipity" / "what does ubiquitous mean?" (looked up on the web)
- A question she can't answer ("who was the first president?"): she offers to look it up – say
  "yes" or "no".
- "Good night", "goodbye"

## If she does not understand

She says "Sorry, I didn't understand that." Questions she cannot answer get "Shall I look it up
on the web?" instead. "Help" shows everything she knows.

## Dates on C:

Since 0.27.0 drive C: keeps a created and a modified date for every file (they live in bytes
the disk already had spare, so 0.26.0 still reads the disk). Files saved before 0.27.0 have no
date; Ruth says how many she had to skip. Saving such a file once gives it a modified date.
`DIR` shows the dates, and Files shows them in Details. Drive B: has always had dates.

## Voice setup (optional)

MOKI 64 has no sound card driver, so Ruth hears and speaks through a small helper on your
computer, `scripts/ruth_helper.py`, which `run.sh` starts for you (like the secure-page helper).
It only listens on 127.0.0.1. Ruth's decisions all happen inside MOKI 64; the helper only turns
speech into text and her answers into speech.

1. **Speech to text** (pick one):
   - `pip install faster-whisper` – best for dictation (punctuation and capitals). The first
     start downloads a model (about 140 MB for `base.en`). Set `MOKIE64_RUTH_WHISPER_MODEL=small.en`
     for better accuracy on a fast computer.
   - or `pip install vosk` and unpack a model from alphacephei.com/vosk/models into your home
     folder (a folder named `vosk-model-...`), or point `MOKIE64_RUTH_VOSK_MODEL` at it.
2. **The microphone:** `pip install sounddevice` (on Linux also `sudo apt install libportaudio2`).
   Without it the helper uses `arecord` (Linux) or `rec` from sox (macOS).
3. **Her voice** is a woman's voice. The most natural one is Piper's "Amy":
   ```sh
   python3 -m pip install --user piper-tts      # add --break-system-packages if pip asks
   python3 scripts/ruth_helper.py get-voice     # downloads Amy (about 60 MB), once
   ```
   Amy is kept in `~/.local/share/piper-voices`, so every new MOKI 64 version finds her (a copy
   left in an older MOKI 64 folder is moved there by itself). Ruth says hello in her voice when
   she is ready after MOKI 64 starts; if she sounds robotic, the run.sh terminal says why
   ("not using Amy: ..."). Without Piper she uses macOS `say` with Samantha, or on Linux `espeak-ng` with its female
   voice (`sudo apt install espeak-ng`; it sounds more robotic). Another Piper voice:
   `MOKIE64_RUTH_PIPER_MODEL=/path/voice.onnx`; another say/espeak voice: `MOKIE64_RUTH_VOICE`.
4. Check it: `python3 scripts/ruth_helper.py check` says what it found and speaks a test line.
5. Start MOKI 64 with `bash run.sh`. The top of Ruth's window says "Say "Ruth" and then what you
   need" when the helper is connected.

No microphone? You can still send Ruth a sentence from another terminal while MOKI 64 runs:

```sh
python3 scripts/ruth_helper.py tell "take a letter to John"
```

Settings: `MOKIE64_RUTH=off` (no helper), `MOKIE64_RUTH_STT=whisper|vosk`,
`MOKIE64_RUTH_TTS=say|espeak-ng|espeak|piper|spd-say|off`, `MOKIE64_RUTH_VOICE=Samantha`,
`MOKIE64_RUTH_WAKE="ruth,hey ruth"`.

**Do I have to say "Ruth" every time?** Start a request with "Ruth" ("Ruth, help"); if she
heard you but you didn't, the top of her window says so (*I heard "help". Start with "Ruth"*).
After she answers, your reply needs no "Ruth" for 6 seconds (12 when she asked you something,
like "Shall I look it up?" – just say "yes"). To have her act on everything she hears, untick
**Wait for "Ruth" before acting** in Control Panel > Ruth (best when nobody else is talking
nearby). "Roof", "Root" and "Rooth" at the start count as "Ruth", since speech recognisers
sometimes write it that way.

Talking with her: start with "Ruth" ("Ruth, help"). After she answers you can reply without
"Ruth" for about 6 seconds, or 12 seconds when she asked you something ("Shall I look it up?" –
"Yes, please."). If you forget "Ruth", the top of her window says what she heard and that it
was not for her. The speech recogniser sometimes writes "Ruth" as "Roof" or "Root"; those
count too.

How the helper hears "Ruth": it cuts what the microphone hears into sentences at short pauses,
turns each into text, and passes on the ones that start with "Ruth" (all of them while she
takes dictation). It does not use a separate wake-word model, so it needs a quiet-ish room and
speech to text running all the time (faster-whisper `base.en` is fine on most computers made
in the last ten years).

## When something does not work

| Ruth's window says | What to do |
|---|---|
| Type below... (Voice: start MOKI 64 with run.sh.) | MOKI 64 was started without the helper, or with `MOKIE64_NET=none` or `MOKIE64_RUTH=off`. |
| Connecting to the voice helper... | The helper did not start; run.sh printed why. |
| Type to Ruth: no speech recogniser is installed | Step 1 above. Typing still works. |
| Type to Ruth: the microphone is not available here | Step 2 above, or check the computer's microphone permission. |
| I heard "...". Start with "Ruth" | She heard you, but the sentence did not start with "Ruth". |
| I am using a plainer voice than Amy's. Why: ... | Amy could not be loaded; the line says what to do. |
| MOKI 64 was started with sudo | Start it as yourself (`bash run.sh`), so her voice reaches your speakers. |

"I didn't find any documents..." for files you know exist: those files were probably saved
before 0.27.0 (no dates yet), or are not Wordsmith/text files (say "files" instead of
"documents" to include every kind).

## For developers

- `include/ruth.hpp` – what she understands (sentences to intents, dates, dictation punctuation,
  spoken sums). Freestanding; shared by the kernel and the tests.
- `kernel/ruth.inc` – her window, what she does, reminders and the voice link.
- `scripts/ruth_helper.py` – the helper (protocol at the top of the file).
- Tests: `tests/ruth.cpp` (understanding), `tests/ruth_gui.cpp` (her window and actions against
  a real JoeFS disk, with screenshots), `tests/ruth_helper_test.py` (the helper's protocol),
  all run by `sh test-ruth.sh`.
- Roll back with `bash rollback-to-0.26.0.sh`.
