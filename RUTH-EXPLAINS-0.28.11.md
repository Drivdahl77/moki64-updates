# Ruth explains MOKI 64 (0.28.11)

Ruth can now tell anyone about the operating system. Say or type:

- "Ruth, explain MOKI 64" or "explain the operating system" - a short tour (four paragraphs).
- "Tell me everything about MOKI 64" (also "all about", "in detail") - the whole story, every topic in order.
- "Who made MOKI 64?" - the author, the history, the logo and how Ruth got her name.
- "What programs come with MOKI 64?"
- "Explain Wordsmith" / "Bookkeeper" / "Navigator" / "My Network" / "the Console" / "the Browser" / "the Calculator" / "Ruth".
- "What drives does MOKI 64 have?" - drive C (JoeFS 64) and drive B (FAT32 exchange disk).
- "How does MOKI 64 work?" - written in C++ and assembly, Limine boot, the voice helper.
- "Is MOKI 64 multitasking?" - several programs open at once.
- "How do I run MOKI 64?" - what you need, and the honest note that most testing is in QEMU.
- "What keys does MOKI 64 use?" - the main shortcuts.
- "What does MOKI 64 stand for?" - the name and slogan.
- "Explain MOKI 64 networking" / "printing".

Say "stop" and she stops talking. The text lives in `include/ruth_about.hpp`, one short paragraph per
entry, so it is easy to correct or add to. Tell me what to change and I will.

Not changed: everything else Ruth does. Fully tested on the host (parser and Ruth window tests);
not yet tried on a real screen or with the real voice.
