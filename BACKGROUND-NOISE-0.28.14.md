# Ruth ignores the TV and background talk (0.28.14)

What was wrong: after every answer Ruth listened for a few seconds without needing "Ruth", and when she
said "I don't know" that opened the window again, so a TV could keep her going.

Now:
- She only listens without "Ruth" right after she has actually asked you a question (for example
  "Shall I ask ChatGPT? Say yes or no."), for 10 seconds.
- In that window she takes only short replies (four words or fewer). A long sentence from the TV is ignored.
- A plain "Sorry, I didn't understand that" no longer opens any window.
- After you say just "Ruth" she still listens for your next sentence for 8 seconds.
- Everything else still needs "Ruth" first. Make sure "Wait for Ruth before acting" is ticked in the
  Control Panel (Ruth page).

Limit: if the TV says "Ruth" or a short "yes"/"no" right after her question, she can still be fooled.
That can't be fully fixed without recognising your voice specifically.
