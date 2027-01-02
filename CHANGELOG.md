## 0.115.0 - Private memory for every program

- Every program has a map of the memory of its own now, with only itself and MOKI on it. Until now all programs were on one map: none could touch MOKI, but a program with a mistake in it (or a bad one) could read or change the memory of another program. Now the processor stops it.
- A program that hands MOKI an address that is not good is stopped, and MOKI carries on. Before, that stopped the whole computer with the red screen.
- To see it: open a game, then type APP TEST 5 (reads the game's memory), APP TEST 6 (changes it), APP TEST 7 and 8 (wrong addresses) in the Console. Each must say that the program was stopped and the system is fine.

## 0.114.0 - Bowling

- Bowling, in the Start menu after Blackjack (or type BOWLING in the Console). Alone, with Rosie, or with Earl and Rosie. Ten frames, strikes, spares and the 10th frame count as in a real alley.
- Left and right (or dragging the ball) choose where you stand, 1 to 5 the curve. Space starts the arrow, Space stops it, and Space throws when the strength is in the green. Easy aim: the arrow stands still, you turn it yourself, and there is no strength to time.
- The pins are real in the sense that counts: they have weight, fall over, roll and knock each other down. Between the head pin and its neighbour is the best place to hit, and a curve helps.
- The ball rumbles and the pins crash, through the sound that Moki Flight's engine uses. Sound: off (or M) stops it.
- The game is kept in BOWLING.TXT in your folder after every ball, with your best game and your average. Close the window or switch off any time: it goes on where you were.

## 0.113.0 - Cash Out

- Blackjack keeps the whole table: the shoe, the bets and the cards, also in the middle of a hand. Close the window whenever you like; the hand goes on where you left it. It is saved after every decision. Save (or V) does it on the spot and tells you whether it worked.
- Cash out (or O twice), between two hands: you leave the table with what you have, and see how this visit went and how all your visits went together. Sit down again, and the house gives you $1,000 to play with.
- When the house stakes you again because you are out of money, that counts against you when you cash out.
- Start over forgets what you took home, too.
- The money you have now stays.

## 0.112.0 - Blackjack

- Blackjack, in the Start menu after Hearts (or type BLACKJACK in the Console). You sit between Earl, who plays by feeling, and Rosie, who plays by the book, against the dealer. Six decks, blackjack pays 3 to 2, the dealer stands on 17. Hit, Stand, Double and Split, with the mouse or with H, S, D and P. Tip shows the best play by the odds.
- Everybody starts with $1,000 of play money. Yours is kept in BLACKJACK.TXT in your folder. Out of money: the house stakes you again. A hand you leave in the middle does not count.
- Solitaire and Blackjack share their cards now (apps/user/cards.hpp). Solitaire looks and plays as before.

## 0.111.0 - Names on the Disc

- Burning a music CD: a box now asks for the album, the artist, the songwriter and a note, and for each song its title, artist and songwriter. Car radios and CD players that know CD-Text show them. Players that do not know it play the disc as always.
- The titles are filled in from the file names, and the length of each song is measured. A song without an artist of its own gets the one of the album.
- What you typed is kept (CDTITLES.TXT in your folder) and comes back when you burn the same songs again.
- "No titles" burns the way it was until now. After a burn MOKI reads the titles back, if the drive can do that.

## 0.110.1 - Room for the Whole Band

- Moki Studio may use up to 3 GB for sound, as far as the computer has it. Until now it stopped at 256 MB, so twelve tracks of a five-minute song did not fit ("Out of memory for audio").

## 0.110.0 - The Whole Drive

- IMAGE NOW saves the whole drive C as one file on the Dell, in Z:\BACKUP\IMAGES, reads it back and checks it. Deleted files that can still be brought back are in it too. Nothing can be saved on drive C while it is made. MOKI never deletes an image.
- IMAGE STICK makes a thumb drive that starts the computer and puts an image back: choose one from the list, it is read and checked first, and only YES changes anything. Only MOKI's own part of the drive is written, and every block is read back. If the line to the Dell breaks it goes on where it was; if the power goes, start again.
- After an image is put back, the thumb drive offers to bring back the files saved since then, from the nightly backup. Until they are back, or you type NIGHTLY RESUME, the nightly backup waits, so that the newer copies stay in LATEST.
- An image holds everything, also accounts and saved logins. Keep it private.

## 0.109.0 - While You Sleep

- NIGHTLY: MOKI backs up drive C to the Dell by itself, every night at the time you choose. NIGHTLY 3:00 AM turns it on. If the computer was off then, it happens after you next log in.
- Z:\BACKUP\NIGHTLY\LATEST is drive C as it was at the last backup. Only what is new or changed is copied. What a file was before you changed or deleted it is kept in Z:\BACKUP\NIGHTLY\OLDER, by date. MOKI never removes anything there.
- You can go on working while it runs. If the Dell does not answer, MOKI tries again every ten minutes, and tells you after the third time.
- NIGHTLY shows how it went; NIGHTLY NOW, NIGHTLY STOP and NIGHTLY OFF do what they say. Passwords, saved logins and C:\TEMP are not copied.

## 0.108.2 - Still There?

- Dell Browser: when you click or type and no picture comes for 3 seconds, MOKI asks the Dell for the whole picture. If that does not come either, though the Dell answers otherwise, MOKI connects again by itself. Your pages stay open on the Dell.
- LAG tells how often that happened and what it was.
- The part that runs on the Dell no longer gives up after five changes of the window's size went wrong in one long session.

## 0.108.1 - Own Clock

- Task Manager: a program on another core no longer shows 100% when it does next to nothing. Every core has its own clock, and MOKI took one core's time minus another's. The Dell Browser did not really use that much.
- Dell Browser: once in a while a delivery from the Dell ended at an unlucky place, and MOKI took it for damaged and connected again. Since the first Dell Browser (0.99.0).

## 0.108.0 - Own Two Feet

- The Dell Browser's work is a program of its own now, outside the kernel, on another core of the processor: the encryption, the unpacking and the pictures. MOKI itself keeps the network connection, the password form and the window.
- When something from the Dell makes it crash, MOKI goes on, and the window connects again by itself to the same browser on the Dell.
- It has its own line in the Task Manager, and End Task works on it.
- It may do two things only: work beside the desktop, and use the one connection MOKI made for it. It cannot reach your files.
- MOKI needs about 15 MB less memory for itself.

## 0.107.0 - All At Once

- Dell Browser: when several small pieces that MOKI sent get lost, all of them are sent again at once, after 0.03 to 0.06 seconds. Before, it was one piece at a time, each after a longer wait, and a video stood still for 0.3 to 0.6 seconds.

## 0.106.0 - Who Is There

- LAG finds out where a video in the Dell Browser gets stuck. When a picture is late, MOKI calls the router and the Dell until it comes, and LAG tells who answered: both, only the router, or nobody. It also shows the last six waits one by one.
- LAG no longer counts the time in which SSH in the Console kept the Dell Browser waiting.

## 0.105.0 - Wide Awake

- Wi-Fi: the card no longer saves power. It could doze for a moment, and until it woke the router kept what was meant for MOKI; that can make a video in the Dell Browser stand still. The battery may last a little shorter.
- LAG tells whether the Wi-Fi card stays awake, how strong the signal is, how weak it has been, and how many frames the card could not deliver.

## 0.104.0 - Say It Again

- Dell Browser: when MOKI asks the Dell for the next picture and the Dell does not confirm it, MOKI now asks again after about 0.04 to 0.2 seconds. Before, it took 0.2 to 0.8 seconds, and the video stood still for that long.
- Wi-Fi: a frame of exactly 512, 1024 or 1536 bytes could get stuck in the card together with the one after it. It gets one extra byte now, as Linux does.
- LAG also tells how often MOKI had to ask the Dell again, and how many Wi-Fi frames could not be handed to the card.

## 0.103.0 - Ask Again

- Network: when a piece that MOKI sent gets lost, it is sent again after 0.2 to 0.3 seconds. Before, that took 1 to 1.5 seconds, and a video in the Dell Browser stood still for that long whenever MOKI's question for the next picture got lost.
- MOKI also tells the other computer exactly which pieces are missing, so that it can send just those again.
- LAG tells how long a video in the Dell Browser had to wait for a picture, and why: a piece got lost, the Dell did not confirm, the rest of a picture did not come, or the Dell sent nothing.

## 0.102.0 - Steady Hand

- Dell Browser: only the part of the page that changed is drawn, and only where you can see it. Before, every picture of a video had MOKI draw the whole desktop again, with every open window.
- Wi-Fi: 48 buffers lie ready for the card instead of one, so it can go on receiving while MOKI is drawing. What came at the wrong moment could get lost before, and had to be sent again; that can make a video stand still.
- LAG also tells how many Wi-Fi deliveries waited at once, and whether there was ever no room left for them.
- Task Manager: the percentage for the memory is no longer rounded down (1.0% was 1.9%).

## 0.101.0 - Lookout

- Task Manager: which programs are running, how much of the processor and the memory each one uses, new every second. Press Ctrl+Shift+Esc, or right-click the taskbar, or use the Start menu.
- End Task closes a program that hangs. It asks first, because what was not saved is lost. The memory comes back at once, and the program can be opened again.
- Performance shows a graph for every core of the processor and one for the memory, over the last minute.
- MOKI itself has a line too, with what it is busy with: drawing the screen, the network, the Dell Browser, or something else.
- Percentages are of the whole computer: on a computer with four cores, a program that keeps one core busy shows 25%.
- Repaired: when Moki Studio crashed or was ended while it played or recorded, the sound chip went on using memory that was no longer Studio's. The sound chip is stopped first now.

## 0.100.0 - Loudspeaker

- An equalizer in the Player. Click "EQ" at the top right: six sliders from deep bass to treble, each with a meter behind it that shows how loud that part of the music is right now. You hear a change at once, while the song plays.
- Settings have names, one for each speaker. Two are there from the start: Headphones, which changes nothing, and Beats Pill, with a little less bass. Change them, or make up to three more (+ New, Rename, Delete).
- It only changes what you hear. Songs on the disk are never touched, and with Headphones (all sliders at 0) or the EQ off every sample is exactly the song's own.
- Sliders pushed up cannot distort: a limiter catches what would be too loud.
- E on the keyboard switches the EQ off and on, to compare. Double-click a slider to put it back to 0; the wheel and the arrow keys move it too.
- Repaired: a program that gave MOKI a file name from the very top of its memory could stop the whole computer.

## 0.99.1 - Boomerang

- The Dell comes back by itself. When the network drops or the Dell is restarted, drive Z: is connected again, in the folder where it was, and the Dell Browser logs in again and shows the page. For that the password for the Dell Browser stays in memory (never on the disk) until you close its window; SMB DISCONNECT ends it for Z:.
- Wi-Fi: a drop is noticed in about 20 seconds instead of 40. After three tries MOKI no longer gives up; it tries every 3 minutes, while nobody is using the computer.
- NO WI-FI and JOINING WI-FI... show above the clock.
- Z: also connects later when the network or the Dell was not there yet at startup.

## 0.99.0 - Open Door

- Dell Browser, in the Start menu: Firefox, Chrome or Chromium runs on the Dell, and you see and use it in a window on MOKI. Real web sites, mail pages, forms, menus and pop-ups work. Make the window any size; the browser follows.
- Everything goes through SSH, encrypted, with your name and password on the Dell. The password is not kept. The first time, the Dell's key is shown and remembered.
- Close the window or turn MOKI off, and the browser keeps running on the Dell; connect again and the page is still there.
- Copy and paste work both ways between the browser and MOKI (text).
- The Dell needs xvfb, x11vnc and python3; the window says what is missing. No sound yet.

## 0.98.0 - Ask Away

- The Browser's address box searches: type words such as Amazon or apple pie recipes and press Enter. A web address (amazon.com) still goes straight there. The search is FrogFind, the one Ruth uses; its pages are plain and open the results as simple pages.
- One word with a slash behind it (dell/) is a computer on your own network, not a search.

## 0.97.1 - Found Again

- The dedication to Ruth (double-click the logo on the desktop) has new words from Joe.

## 0.97.0 - Picture Book

- Files can show a folder as icons, with the name under each picture. The two small buttons at the top right of the list switch between list and icons; so does a right-click on an empty place.
- Every folder remembers how you like it. Apps, Games and My Programs start as icons, all others as a list.
- Programs have their own pictures and proper names (Calculator, Control Panel). A program you wrote yourself gets a small window with its first letter. Folders, songs, pictures, texts, sheets, PDFs and code each have a picture.
- The arrow keys go in all four directions among the icons. Shift, Ctrl and the wheel work as in the list.
- Double-clicking SAVER.APP opens the Control Panel, where the screen saver is set.

## 0.96.0 - OldTimer

- Drives set up as FAT16 work as drive B:, to read and to write: older and small thumb drives and cards (up to 2 GB), and Zip disks in a USB Zip drive. The tiny FAT12 ones too. MOKI now uses FAT12, FAT16, FAT32 and exFAT; only NTFS is left out.
- On these drives the top folder has a fixed size (mostly 512 places; a long name takes several). When it is full MOKI says so; folders have no such limit.

## 0.95.0 - HomeMade

- Moki Code: write programs in C and run them, all on MOKI. Start menu, Moki Code. Run (F5) compiles and starts the program; a mistake is shown at its line, and so is the place where a program crashed. With examples, a list of everything a program can use, colors, undo and find.
- Double-clicking a .C or .H file opens it in Moki Code.
- Programs from books with main() and printf work: they get a window for what they print.
- My Programs has Hello and Set List in it when it is empty.
- The toolkit has letters of one width, the mouse wheel, questions with three buttons, printing to the screen and assert. Page Down no longer counts as Enter in toolkit programs.

## 0.94.0 - BigStick

- Thumb drives and cards set up as exFAT work as drive B:. That is how most of them over 32 GB are sold, and Windows, Macs and Linux use the same. Open, copy, save, rename, delete, play songs, burn from it, eject: everything as before. Nothing has to be formatted.
- A file on an exFAT drive may be larger than 4 GB.
- Two seconds after the last change MOKI marks the drive as put away properly. Pulling it out in the middle of saving loses at most the file that was being saved, not the one it was to replace.
- Names with letters that MOKI cannot show (such as the e with an accent) get the nearest letter and four signs behind a ~, so that every file can still be opened: "Beyonce - Halo~4880.wav". On the drive the name stays as it was.
- FORMAT B: still makes a FAT32 drive.

## 0.93.0 - OwnTools

- MOKI can run programs of our own with a window: double-click any .APP file on C:, a thumb drive, a disc or the Dell. Start menu, My Programs shows the ones kept in C:\PROGRAMS.
- They are made with the new toolkit (toolkit/README.md): buttons, text fields, lists, questions, drawing, files, the clipboard and the clock. The first ones: Hello and Set List.
- Such a program can only use its window, files, the clipboard and the clock. If it crashes, only its window closes. If it hangs, MOKI goes on, and its X closes it the second time.
- APP B:\NAME.APP in the Console opens one from another drive.

## 0.92.1 - QuietDisc

A disc that is already in the drive when MOKI starts no longer opens the Player or Files by itself. It is on D: and in the Player's Disc tab as always. A disc that you put in later still opens.

## 0.92.0 - TankFull

- A battery gauge in the taskbar, beside the clock: how full, green with a lightning mark while plugged in, yellow under 20 and red under 10 percent. Click it: how long the battery lasts or how long until it is full, how much it still holds compared to new, and a slider for the brightness of the screen. MOKI remembers the brightness.
- At 10 and at 5 percent it says by itself that the battery is almost empty.
- The laptop's keys for brighter and darker work if the laptop passes them on.
- In the Console: BATTERY, and BRIGHT 60 (from 5 to 100).
- A computer without a battery that MOKI can read looks as before.

## 0.91.0 - FirstTake

- Moki Studio records on the laptop: from the built-in microphone, or from one in the headphone jack. The Input button switches between Mic and Jack. The tuner hears them too.
- HDA MIC in the Console tries the built-in microphone (HDA MIC JACK the one that is plugged in): five seconds, how loud they were, and it plays them back. HDA MIC LEVEL 20 sets how much louder microphones are made (0 to 50 dB) until the next restart.

## 0.90.0 - ElbowRoom

- Drive C can have 8191 files and folders instead of 255, and Undelete can keep 64 deleted files instead of 8. Type GROW FILES in the Console (admin) to switch the drive over. Nothing changes until then, no file moves, and GROW FILES BACK undoes it while there are 255 or fewer.
- After GROW FILES, MOKI 64 0.89.1 and older cannot open drive C. They refuse it and leave it alone.
- Files shows folders of up to 2048 things (256 before), the Open and Save boxes of Wordsmith and Bookkeeper 1024 (256), DIR 8192 (1024), and a * in the Console takes 2048 files at a time (256). Deleting a folder with more than 96 things in it works.
- FREE says how many files there is room for.
- Deleting many files at once no longer stops now and then with CLOCK INVALID OR BACKWARDS.

## 0.89.1 - HighNotes

Songs of 48000 a second (and 88200, 96000 and others) keep all their treble when they are changed to another rate: on a music CD, as an MP3, and when mastering songs that are neither 44100 nor 48000. Before, the treble was dulled (a fifth weaker at 16000 Hz) and a little noise came with it. Songs of 44100 a second were always right and come out exactly as before.

## 0.89.0 - MovingTruck

Copying shows how far it is: a box with a bar, the percentage, the MB, the time left and Cancel, and the pointer keeps moving. Until now Paste stood still until everything was done. A copy from one folder on the Dell to another is made by the Dell itself, so the songs no longer cross the network twice; if the Dell cannot do that, it goes over the network like before. A new name on the Dell is only a new name: before, the whole file was fetched, sent back and the old one deleted. Moving inside one drive is also only a new name, for folders too (on C: a folder could not be moved into another folder). Nothing is ever written over; when a copy is stopped or fails, the half file is taken away again, and a move deletes the original only after its copy is complete. In the Console REN, MOVE and COPY work between places on Z:.

Mastering from Files: the button Bits chooses 16, 24 or 32 bits for the new songs (Console: MASTER FOLDER 2 24). Songs of 24 and 32 bits are now mastered with all their bits, also when the new song has 16; before, they were cut to 16 first. The 32-bit file holds the same sound as the 24-bit one, like Mix down in Moki Studio.

## 0.88.1 - LonesomeTown

0.88.0 called every song empty when making an MP3 or burning a music CD (the kernel runs no start-up code for its variables, and one new value was not zero). Fixed, and the tests now begin the way the kernel does. Songs on the Dell or a thumb drive are brought into memory before they are mastered, and new songs go to the Dell in pieces, so the screen does not stand still.

## 0.88.0 - AlbumDay

Mastering several songs at once. In Files select the songs (.wav or .mp3), right-click and choose Master: pick a style (the seven of Moki Studio's Mastering page) and a loudness once, press Start, and every song gets the same treatment and comes out equally loud. The new songs are called NAME master.wav and stand beside the old ones, which are not changed. A song of 44,100 or 48,000 a second stays so. In the Console: MASTER FOLDER or MASTER SONG.WAV, and a number for the style.

## 0.87.0 - Shrinker

MOKI makes MP3s. In Files select .wav songs, right-click and choose Make MP3: the MP3 appears beside the song, about a fifth of the size (256,000 bits a second), and the song stays. Songs on a disc, also the tracks of a music CD, go to your MUSIC folder. Nothing is written over. Stop ends it. In the Console: MP3 SONG.WAV or MP3 FOLDER. Messages say "select" instead of "mark".

## 0.86.0 - TapeDeck

MP3 songs. They play in the Player (My Music, the shared folder, thumb drives, discs with files, the Dell), with PLAY in the Console, and by opening them in Files; and they can go on a music CD, mixed with .wav songs. On a disc with files an MP3 stays an MP3. The decoder is minimp3 (public domain, github.com/lieff/minimp3), changed to count in whole numbers. After a burn MOKI says how long it took: writing, at what speed, and finishing.

## 0.85.0 - CampfireCD

MOKI burns CDs. In Files mark songs, files or folders, right-click and choose Burn to disc. Songs (.wav) can become a music CD for the car or the stereo; anything can go on a disc with files. Practice goes through the whole burn without writing. Afterwards MOKI reads the disc back and says whether it is right. Used rewritable discs (CD-RW) are erased first, after a warning; Return never starts a burn. In the Console: BURN MUSIC FOLDER, BURN FILES FOLDER, BURN PRACTICE ..., BURN ERASE. Only CDs, not DVDs yet. Messages break their lines between words.

## 0.84.2 - Jukebox

The Player plays songs straight from a thumb drive: it has a fourth tab, Thumb Drive, and a song on B: opened in Files plays too. So does PLAY B:\SONG.WAV. When the drive is ejected or pulled out the song stops. Discs: the disc drive is drive D:. A disc with files opens in Files, a music CD opens in the Player's new Disc tab with every track as a song (tracks can be copied to C: or B: like files). Right-click D: and choose Eject, or type EJECT D:. DIR, TYPE, COPY and PLAY work on D: in the Console. Discs are only read, never written. A movie DVD shows its files; MOKI does not play movies.

Thumb drives can be formatted (FAT32): right-click B: in Files and choose Format, or press Format in the message about a drive MOKI cannot use, or type FORMAT B: NAME. It names the drive, warns that everything is erased and only starts with the button (or YES). Pressing Return does not start it.

CORES TEST times one core twice, with the others asleep and awake, because 0.71.66 never let them sleep.

## 0.84.1 - EasyOut

Eject with the mouse: right-click B: in the list on the left of Files, or an empty place in one of its folders. A message says when the drive can be pulled out, or that it did not answer. The messages about which copy of a program was loaded no longer show in the Console.

## 0.84.0 - PlugIn

Thumb drives. Plug one in and it becomes drive B: and opens in Files by itself; pull it out and it goes away again. Copying works both ways, in Files and in the Console. EJECT makes sure everything is written before you pull it out. MOKI uses drives set up as FAT32; for exFAT, NTFS and FAT16 it says so and leaves them alone. The pointer is a paw again over a link in the Browser. CORES TEST does the same job as in 0.71.66 and shows the times.

## 0.83.2 - TryAgain

0.83.0 restarted over and over on Joe's laptop. Cause: while starting the other processor cores it changed a read-only bit in a processor setting (EFER.LMA). Intel processors ignore that; AMD's answer with a fault, and at that moment the core had no table of what to do with faults, so the whole computer restarted. Now that bit is left alone and the tables come first. Safety net: a note (C:\SYSTEM\CORES.TRY) is left just before the cores are started; if it is still there at the next start, MOKI runs on the first core only and says so (CORES RETRY tries again). UPDATE no longer writes over the previous version when that is the one you started. When the saved Wi-Fi does not start with MOKI, it is tried again by itself, up to three times.

## 0.83.0 - MovingDay

Made ready to take over from 0.71.66. Program files an older MOKI left in C:\APPS and C:\GAMES are not run any more (they were made for the older one); the programs inside this version run, and the old files stay where they are because the previous version in the boot menu uses them. The same for C:\APPS\PERMS.TXT. APP INSTALL leaves them alone too. With many windows open the buttons on the taskbar get narrower instead of running under Ruth and the clock.

## 0.82.0-dev - Upstairs

Programs use the memory above the first gigabyte (up to 64), so the memory below stays free for MOKI and the devices. MEM shows both.

## 0.81.0-dev - LongArm

SSH: work on another computer over an encrypted link (SSH USER@COMPUTER), or run one command there. The first time MOKI shows that computer's key and asks; it is kept in C:\SSH\KNOWN.TXT, in the same form as 0.71.66, and a changed key stops the connection. DELL starts the helper on the Dell. BACKUP copies your folder to Z:\BACKUP\NAME-YEAR-MONTH-DAY. LAG shows the longest pauses in the system. JS runs a JavaScript file with C:\APPS\QJS.APP.

## 0.80.0-dev - NewLocks

Secure web pages with TLS 1.3, the newest kind, besides TLS 1.2: sites that turn the older one down now open. MOKI asks with 1.2 first, asks again with 1.3 when a site refuses, and remembers which sites want it. New Console commands: HTTPS (FETCH for secure addresses) and NETTIME (how long the last secure pages took). When a site is refused the message says why in plain words.

## 0.79.0-dev - SecondOpinion

A second Browser window: Ctrl+N goes to the other window (and opens it the first time), and right-clicking a link offers Open Link in New Window. Each window has its own page; when both load at once they take turns. Wi-Fi watches its own link: 30 seconds of silence brings a question to the router, no answer in 10 more means the link is gone, and MOKI joins the saved network again, up to 3 times. WIFI DROP tries it on purpose. WIFI START leaves a working link alone (WIFI START FORCE does not). The mouse wheel scrolls the Browser only when the pointer is over it.

## 0.78.0-dev - StraightFromTheSource

Moki Flight has its engine sound back: it follows the throttle, stops when another window is in front, and gives way to music. UPDATE fetches straight from GitHub over a secure connection, and by way of the Dell only when that does not work. New: UPDATE ALL downloads and checks everything, asks YES once, installs and restarts; the old version is kept. Programs bigger than 1 MB can be installed too. The build stops when the VERSION file is blank.

## 0.77.0-dev - PushIn

Buttons in programs (Studio, Wordsmith, Bookkeeper, Browser, My Network, Settings) sink in while the mouse holds them and act when let go; slide off first to change your mind. Moki Studio keeps the songs of someone who is not an administrator in their own folder, C:\USERS\NAME\STUDIO: before, they could not save on C:. This was all that the finished 0.71.66 Studio had and ours did not.

## 0.76.0-dev - ManyAtOnce

Files: several items at once (Ctrl or Shift with a click, Shift with the arrows, Ctrl+A), Copy, Move and Paste with Ctrl+C, Ctrl+X and Ctrl+V, Copy path, and a delete box with Delete (can be brought back) and Forever. Right-click an empty place: Undelete lists the deleted files and puts one back. Moving to another folder is no longer refused. Console: mark text with the mouse to copy it, Ctrl+V pastes.

## 0.75.0-dev - OpenForBusiness

The newer Browser is back, from its finished 0.71.66 file: scripts run and pages can fetch data. Secure (https://) pages open without any helper; a site whose certificate is for another name, out of date or from an authority MOKI does not know is refused, and FETCH says why. Big programs get their memory only as they use it.

## 0.74.0-dev - BackInTheAir

Moki Flight and Hearts are back, from their finished 0.71.66 files: in the Start menu, or type FLIGHT or HEARTS. Flight keeps the pilot's file as before; its engine sound is still missing. While a program is busy its window shows its last picture instead of Working... Messages no longer draw over the desktop. An interrupt nobody asked for is ignored instead of stopping the program that was running.

## 0.73.0-dev - AllHands

The other processor cores run programs. A call that takes long, a program's worker and the background programs each get a core of their own while there are enough; the first core keeps the desktop going and answers what the programs ask for. New Console command CORES (CORES TEST times all cores against one, CORES OFF goes back to one). A paused program's math registers are now kept too: before, two programs doing decimal math could have spoiled each other's numbers.

## 0.72.0-dev - TakingTurns

A program that is busy no longer freezes the desktop and is no longer stopped after 3 seconds. The timer pauses it, everything else gets its turn, and it carries on where it was. Keys and clicks for it wait until it is done; its window says Working... meanwhile. New Console command TASKS: which programs are loaded, what they are doing, and how much processor time they have used. TASKS STOP NAME ends one.

## 0.66.83 - BluetoothTone

New Console command BT TONE: pairs with the speaker, opens an audio stream (L2CAP, AVDTP, SBC) and plays a 5 second test tone. Kernel only.

## 0.66.82 - MokiStays

MOKI asks for the admin password only once per login, like sudo. MOKI OFF locks it again. Logging out also locks it. Kernel only.

## 0.66.81 - BluetoothPair

New Console command BT PAIR: finds the strongest Bluetooth audio device, connects, pairs (just works) and turns on encryption. Kernel only.

## 0.66.80 - Bluetooth2

BT now also listens for low-energy devices for 6 seconds, searches 13 seconds, and prints what the radio heard. Kernel only.

## 0.66.79 - Bluetooth

New Console command BT: starts the laptop's Realtek Bluetooth radio (sends it its firmware from your Linux, rtl_bt/rtl8821c_fw.bin) and lists nearby Bluetooth devices. No pairing or sound yet. Kernel only.

## 0.66.78 - PadSwitch

Alt+T switches the touchpad off and on; "PAD OFF" shows above the clock while it is off. Kernel only.

## 0.66.77 - BrowserSidebox

Browser: float:left, height, min-height, and inch/cm/mm sizes. Run APP INSTALL, then restart.

## 0.66.76 - BrowserPictures2

Browser: fixes 0.66.75 (the program was too big to load). Run APP INSTALL, then restart.

## 0.66.75 - BrowserPictures

Browser: pictures. PNG and JPEG (including progressive) are shown in pages, from the net and from drive C:. Run APP INSTALL, then restart.

## 0.66.74 - BrowserBoxes

Browser: CSS boxes. width, max-width, margin (margin:0 auto centers), padding, borders, list-style:none and text-transform now work. Run APP INSTALL, then restart.

## 0.66.73 - BrowserSheets

Browser: style sheets in separate files (<link rel=stylesheet>). A web page shows at once, then the Browser fetches up to 6 of its style sheets (http and, with the helper, https) and draws the page again with them. A sheet that cannot be fetched is skipped. Pages on drive C: also read style sheets that sit next to them. Run APP INSTALL, then restart.

## 0.66.72 - BrowserCss

Browser: style sheets (step 1). Pages now show their colors, page backgrounds, boxes with a fill color, centered and right-aligned text, bigger or smaller text, bold or plain, links without underline, and parts the page hides. It reads <style> blocks, style="" attributes and the old color attributes. Style sheets in separate files (<link>) come in the next step. Text that would be unreadable on its background is drawn in a plain color instead. Run APP INSTALL, then restart.

## 0.66.71 - BrowserBookmarks

Browser: bookmarks. Ctrl+D adds the page, Ctrl+B or the new star button shows the list (about:bookmarks) with a remove link beside each. Saved in C:\BOOKMARKS.TXT. Run APP INSTALL, then restart.

## 0.66.70 - BrowserFind

Browser: Ctrl+F finds words on the page (not case sensitive, phrases work). Matches are highlighted, the current one in orange; Enter or Down goes to the next, Up to the previous, Esc closes. Run APP INSTALL, then restart.

## 0.66.69 - WifiSpeed2

SPEED now counts every byte that arrives and stops after 8 MB, so the reading is true for big files. Kernel only: APP INSTALL is not needed. Restart after building.

## 0.66.68 - WifiSpeed

New Console command SPEED http://address/file: times a download and reports KB/s, frames received, dropped and failed. Kernel only: APP INSTALL is not needed. Restart after building.

## 0.66.67
- UNDELETE /OLD: files whose 10 days of protection ran out can be brought back while nothing has been written over their space. UNDELETE /OLD lists them (and says if the space is still unused); UNDELETE /OLD ID [NEWPATH] tries to recover one. Notes are kept for the last 11 such files, only for files that expire after this release. DELETE /P (permanent) leaves no note. The disk layout is unchanged (the notes live in spare bytes). Kernel only.

## 0.66.66
- Print preview in Wordsmith and Bookkeeper. File now has Print... (prints at once) and Print Preview... (shows each page the way it will print, with Prev, Next, Print and Close). Over the page the pointer is a magnifying glass; each click zooms (100%, 150%, 200%, back); the wheel and arrow keys move around when zoomed. Bookkeeper's preview shows its colors. Printed pages are unchanged (still gray). Programs changed: type APP INSTALL after building, then restart.

## 0.66.65
- The last two old built-in programs, Wordsmith and Bookkeeper, are out of the kernel. Everything now runs as a program. Their right-click menus, printing, and typing code are gone from the kernel. Ruth can still open files and answer, but she cannot type, edit, count words or print in Wordsmith or Bookkeeper until she is reconnected to the programs. Kernel only.

## 0.66.64
- The old built-in Browser is out of the kernel: Start > Browser, Ruth's web pages and searches, and links from My Network all use the Browser PROGRAM. The network stays in the kernel. If the program cannot load, a message says to run APP INSTALL and restart. Kernel only.

## 0.66.63
- The old built-in My Network window is out of the kernel: Start > My Network, Ruth's scan and APP NETWORK all use the My Network PROGRAM. The scanner itself stays in the kernel (it needs the network card). If the program cannot load, a message says to run APP INSTALL and restart. Kernel only.

## 0.66.62
- The old built-in Player is out of the kernel: Start > Player, double-clicking a WAV, and APP PLAYER all use the Player PROGRAM. If it cannot load, a message says to run APP INSTALL and restart. The sound driver and the music-keeps-playing behaviour are unchanged. Kernel only.

## 0.66.61
- The old built-in Calculator is out of the kernel: the kernel now only hosts the Calculator PROGRAM's window. If the program cannot load, it says so (APP INSTALL, then restart) instead of opening an old copy. Host tests still build the old code. Kernel only.

## 0.66.60
- Scripts: ECHO (and STOP) now work after IF, so the sample's line "IF EXISTS ... ECHO ..." no longer ends in BAD ARGUMENTS. Kernel only.

## 0.66.59
- Print Queue window: Start menu > Print Queue (or PRINTQ WINDOW in the Console) shows the jobs waiting, which one is sending, failed jobs with the reason, and the last results. Click a job, then Cancel or Retry; Clear failed removes all failed ones. Up/Down select, Delete cancels, Enter retries. On a 640x480 screen the Start menu rows are a little tighter to fit the new row. Kernel only.

## 0.66.58
- Print queue: up to 3 jobs wait in line and are sent one at a time, in the order chosen. Print no longer says "Already printing"; it says how many jobs are ahead, or that the queue is full. A job that fails is kept so it can be tried again. Console: PRINTQ lists the line; PRINTQ CANCEL n, PRINTQ RETRY n, PRINTQ CLEAR. Jobs are forgotten at restart. include/printqueue.hpp, tests/printqueue.cpp. Kernel only.

## 0.66.57
- The Start menu's Calculator (and Ruth's "open the Calculator") now open the Calculator PROGRAM outside the kernel, as the other programs do. Before this they opened the old copy inside the kernel; the program only ran from APP CALC or by opening CALC.APP. If the program cannot load, the built-in copy still opens as a safety net. Kernel only.

## 0.66.56
- Service manager, first version: boot now goes through a list of services (include/services.hpp, kernel/services.inc) in the same order as before. SERVICE lists them; SERVICE START|STOP|RESTART NAME; SERVICE ON|OFF NAME chooses what starts at boot (C:\SYSTEM\SERVICES.TXT; DISK and ACCOUNTS always start). HELP SERVICE. Kernel only.

## 0.66.55
- Scripts: RUN NAME runs C:\SCRIPTS\NAME.MOKI, a text file of Console commands. Lines: command, # or REM comment, ECHO, REPEAT n ... END, IF [NOT] EXISTS path command, STOP; %1..%9 are the words after the name. A mistake stops the script and says the line. RUN /SAMPLE writes a sample. HELP RUN. include/script.hpp, tests/script.cpp. Kernel only.

## 0.66.54
- Permissions, step 3: each program's list can now come from the file C:\APPS\PERMS.TXT (APP INSTALL writes it if missing). A program named in the file uses the file's list; others keep the built-in one; lines not understood are left out. APP PERMISSIONS RELOAD / RESET. Kernel only: no program changed.

## 0.66.53
- Permissions, step 2: the kernel now refuses a call a program is not allowed to make (include/permissions.hpp: allowed_in_slot / allows, checked at the top of userland::syscall). A refused call gives the program the usual "refused" answer (all ones), counts, and the first eight are written to the log ("CALC ASKED FOR Files (CALL 22) AND WAS REFUSED"). Console: APP PERMISSIONS shows whether the checking is on, how many calls were refused, and the last one; APP PERMISSIONS OFF / ON switches the checking (for finding a problem). The two test programs and any slot with no name may only draw, log and quit. More checks in tests/permissions.cpp.
- Kernel only: no APP INSTALL needed.

## 0.66.52
- Permissions, step 1 (nothing changes on the screen): include/permissions.hpp names thirteen kinds of permission (copy/paste, files, file manager, print, internet, home network, server files, sound, big memory, settings, background thread, console, clock) and says which kernel call needs which. A table gives each of the 13 programs the kinds it is allowed. tests/permissions.cpp checks the table; tests/check_permissions.py reads every program's source and checks it never asks for something it is not allowed. PERMISSIONS.md shows the table in plain words. Next step: the kernel refuses a call a program is not allowed to make.
- Kernel and programs are unchanged: no APP INSTALL needed.

## 0.66.51
- Log Out: a new item in the Start menu, just above Restart. Like Restart it asks for a second click. It closes every window the way its X button does (a program with unsaved work asks first, and the log out waits until you answer), saves the history, shows the login screen, and opens the desktop for whoever signs in. The Console window starts fresh for the next person. The Console command LOGOUT still works from the full-screen console; in the Console window it now points to the Start menu.
- Kernel only: no APP INSTALL needed.

## 0.66.50
- Settings has a new Screensaver page (between Mouse and Ruth): start after Never, 1, 5, 10, 30 minutes or 1 hour; four looks (Waves, Stars, Clock, Logo); and a Try it now button (starts after two seconds). New looks in the screensaver program: stars flying toward you, a big clock that drifts around the screen (12 or 24 hour as set on the Date & Time page), and the MOKI 64 name bouncing and changing color at each bounce. Kept in SETTINGS.TXT (SAVER, SAVERLOOK). New calls 102 to 104 (Settings) and 105 (screensaver: the local time).
- The page numbers in Settings changed (Screensaver is page 4): Ruth, Search Path, Accounts and About moved down one.
- Program files changed (Settings, Screensaver): run APP INSTALL, then restart.

## 0.66.49
- Screensaver: after 5 minutes with no key and no mouse movement the screen shows slow, dark color waves. Any key or mouse movement brings the desktop back (and is not passed on to a program). It is a program outside the kernel (apps/user/saver_app.cpp, built-in copy plus C:\APPS\SAVER.APP, the fifteenth program slot; kernel/saver.inc). Console commands: SAVER (show the time), SAVER 10 (minutes, 1 to 240), SAVER OFF, SAVER NOW. Saved in SETTINGS.TXT as SAVER=minutes. A Settings page for it comes later.
- New program file: run APP INSTALL, then restart.

## 0.66.48
- The Console window is now a program outside the kernel (apps/user/console_app.cpp, built-in copy plus C:\APPS\CONSOLE.APP, the fourteenth program slot). The program draws the window, edits the command line, keeps its place in the history, and scrolls. The commands themselves still run in the kernel (the kernel hands each line to its command parser and keeps the words in the window's scrolling text). New calls 97 to 101 (kernel/conp.inc). The old Console window code in the kernel is gone. The full-screen text console is unchanged.
- New program file: run APP INSTALL, then restart.

## 0.66.47
- Clean-up: the old Control Panel pages are gone from the kernel (Date & Time, Desktop, Mouse, Ruth, Search Path, Accounts, About). Settings is only the Settings program now. If that program ever cannot start, the window says so instead of showing an old page. The kernel keeps only what the program asks for (the clock, the saved settings, Ruth's values, the search path). No program files changed.

## 0.66.46
- Solitaire is now in the Start menu (after Moki Studio), with a playing-card icon, and can be dragged onto the desktop as an icon like the other programs. The card picture is drawn with boxes, so there is no new picture file. A 640x480 screen gets slightly tighter Start menu rows so the extra row fits (kernel/start_menu.inc). No program files changed.

## 0.66.45
- Studio: loading from Z: now runs in the background too, so the desktop no longer freezes while a song comes across the network. A file from Z: is read in pieces of 32 KB with "Loading from Z:... 42%" showing (new calls 94 zr_begin, 95 zr_chunk, 96 zr_end in kernel/progfs.inc and kernel/smb_shell.inc). Covers: Load tracks, opening a song, Import, and opening a file for mastering. Mastering used to read a stereo file from Z: twice; now the second pass uses the copy already in memory, so it takes about half as long. Files on C: and B: are the same as before.
- Program files changed (Studio): run APP INSTALL, then restart.

## 0.66.44
- Fix: a file on Z: showed a size of 0 to programs, so Studio (and any program that sizes a file first) made a 1-byte buffer and loading failed with "The file is too large." Now a file on Z: has its real size (kernel/smb_shell.inc z_size, kernel/progfs.inc, kernel/zhooks.inc). Loading a song or a WAV from Z: into a track, and into the mastering side, should work. No program files changed.

## 0.66.43
- Fix: programs always saw the generic "The file could not be saved." because reading the reason (call 28) cleared it first (kernel/progfs.inc). Now the real reason shows, for every program. Studio's background save to Z: also says which step failed (opening, sending or closing).
- Program files changed (Studio): run APP INSTALL, then restart.

## 0.66.42
- Multitasking, step 2: a program can now have a worker, a second thread that the timer pauses and the desktop gives turns to (new calls 88 worker_start, 89 worker_state, 90 worker_done in kernel/userland.inc; bg_slice/bg_next now serve any program with a worker).
- Moki Studio uses it: saving a song to Z: and mixing down to Z: now run in the background, and the file goes across in pieces of 32 KB (new calls 91 zw_begin, 92 zw_chunk, 93 zw_end in kernel/progfs.inc and kernel/smb_shell.inc), so the desktop keeps running (clock, mouse, other windows) instead of freezing. While it works the Studio window shows what it is doing and ignores clicks and keys; when it is done it shows the usual 'Saved' or 'Mixed' message. Saves to C: and B: are unchanged. If the kernel cannot start a worker the save runs the old way.
- Program files changed (Studio): run APP INSTALL, then restart.

## 0.66.41
- Fix: background programs now also get their turns while the full-screen Console waits for a key (kernel/main.cpp). Before, they were only given turns by the desktop loop, so at the Console APP BG STATUS stayed at 0.

## 0.66.40
- Multitasking, step 1: two background programs can now run at the same time. The timer pauses each one after a short slice and the desktop gives them turns, so both keep counting while the desktop stays quick. New: APP BG START 2, APP BG STATUS 2, APP BG STOP 2 (the second test program lives in program part 13, procs[12]); the first is unchanged. bg_slice(part) now works for any part, with bg_next() taking turns (kernel/userland.inc). No program files changed.

## 0.66.39
- The Ruth and Search Path pages of Settings now run in the Settings program (apps/user/settings_app.cpp), so every page is outside the kernel. Same look and behavior: Ruth's voice, speed, wait time, your name and return address (kept as you type), and the search path list with Move Up, Move Down, Remove, Defaults and Add. Ruth stays hidden until asked for. New calls 84-87 (cp_ruth, cp_ruth_do, cp_path, cp_path_do) in kernel/spp.inc, cpr_text/cpr_do in kernel/ruth.inc. The old in-kernel pages stay only as the fallback if the program cannot load.
- Program files changed: run APP INSTALL, then restart.

## 0.66.38
- A regular user can no longer CD above their own places in the Console: CD to C:\\, C:\\USERS or another person's folder is refused with the usual access message. Their own folder, SHARED and the read-only folders still work. Admins and Operators are not affected (include/joefs64.hpp chdir now asks the permission check). No programs changed, so APP INSTALL is not needed.

## 0.66.37
- In Wordsmith the pointer turns into a paw while it is over a misspelled word (the one with the red wavy line), so you know a right-click will offer corrections. It goes back to the arrow when you move off. The Wordsmith program answers every hover with bit 2 set when the pointer is on a misspelled word (kernel/spell.inc sp_over_misspelled, kernel/ws.inc, kernel/pointer.inc paint_paw); the desktop now restores a little more screen around the pointer so the paw leaves nothing behind.

## 0.66.36
- A regular user's Console now starts in their own folder (C:\\USERS\\NAME) after logging in, so DIR, EDIT and the rest work there at once. Operators and Admins start at the top of C: as before (kernel/login.inc accounts_begin_session).

## 0.66.35
- The Console follows the same folder rules as the Navigator. For a regular user: C:\\ itself and C:\\USERS cannot be listed; only their own folder, C:\\SHARED (changeable) and C:\\APPS, BASIC, DOCS, GAMES, STUDIO (read only) can be read; every other top folder (BIN, SPARE, TEMP...) is closed. DIR now applies the permission check, so a listing shows only what the person may read (before, DIR showed every folder in the file system). Z: and B: are unchanged. Operators and Admins are not affected (include/accounts.hpp allowed(), kernel/dir.inc read_c).

## 0.66.34
- A person's documents now go to their own DOCUMENTS folder by default: the Wordsmith and Bookkeeper Open/Save boxes, Ruth's "save", and the first entry of a new search path (kernel/accounts_core.inc user_docs_folder; new call 83 docs_folder(buf,cap) for programs). Before, they started in C:\\DOCS, which is now read-only for regular users. With nobody logged in, or no DOCUMENTS folder, the old defaults stand.

## 0.66.33
- Fix: after LOGOUT and a new login, the Files window (Navigator and the Files program) now follows the new person: a regular user lands in their own folder instead of "This folder could not be read" (the program asks again who is logged in whenever it reloads; login.inc refreshes it).

## 0.66.32
- A regular user (not Operator or Admin) now has two places on C: -- their own folder (C:\\USERS\\NAME) and C:\\SHARED -- and cannot go above them. In both Navigator and the Files program: the folder tree starts at those two places, Up stops at the top of each, Home goes to their own folder, and typing C:\\ or C:\\USERS or another person's folder gives "Access denied. That is above your folder." (kernel/navigator.inc user_path_ok/at_user_top; new call 82 fm_home for the Files program). Admins and Operators see everything as before.
- Also visible to a regular user, read-only (open and run, but not change): C:\\APPS, C:\\BASIC, C:\\DOCS, C:\\GAMES, C:\\STUDIO (kernel/navigator.inc user_tops; include/accounts.hpp allowed(); call 82 now returns the list of top folders).
- Before this, a regular user could see and list another person's folder in Navigator.

## 0.66.31
- Settings (the Control Panel) is now a program outside the kernel (apps/user/settings_app.cpp, C:\APPS\SETTINGS.APP, slot 12; kernel/spp.inc is its host). It draws and runs Date & Time, Desktop, Mouse, Accounts and About This PC. The Ruth and Search Path pages are still drawn by the kernel; whichever page is showing decides who draws the window. The values stay in the kernel (new calls 76-81: info, set, page, about, accounts, icon). If the program cannot load or stops, the built-in pages take over. APP SETTINGS and double-clicking SETTINGS.APP open it.

## 0.66.30
- My Network is now a program outside the kernel (apps/user/lan_app.cpp, C:\APPS\NETWORK.APP, slot 11; kernel/lanp.inc is its host; the same kernel/lan.inc built with LAN_PROGRAM). The scanner stays in the kernel (new calls 70-75: lan_info, lan_start, lan_stop, lan_hosts, lan_text, lan_web). Device description types moved to include/netscan_types.hpp. Built-in window is the fallback.
- Fix: opening a file from the Files program now waits until the Files program has answered (a program cannot be called inside another program's call; before, Wordsmith or Bookkeeper could have been wrongly dropped for the built-in one).
- Fix: the Browser's right-click Copy commands now work (call 7 clip_put).
- Fix: program slots that were never set up at start-up (HAS 0 OF 0 PAGES) are now set up when first used; this was the cause of "NOT ENOUGH MEMORY TO START THE PROGRAM". The message also now shows the page numbers.

## 0.66.29
- The Files window is now a program outside the kernel (apps/user/files_app.cpp, C:\APPS\FILES.APP, slot 10; kernel/fmp.inc is its host). The program is the window: folder tree, address box, Back/Forward/Up/Home/Refresh, file list, selecting, scrolling. The kernel keeps reading the folders (new calls 64-69: fm_list, fm_where, fm_select, fm_info, fm_do, fm_label) and the right-click menu and file boxes (Copy, Move, Rename, Delete, Properties, New Folder), which work on the folder and item the program reports. Built-in Files is the fallback.

## 0.66.28
- The Browser is now a program outside the kernel (apps/user/web_app.cpp, C:\APPS\BROWSER.APP, slot 9; the same kernel/web.inc compiled with WEB_PROGRAM). The kernel keeps the network (new calls 56-63: net_info, dns_start/poll/abandon, http_start/poll/read/cancel); URL and reply parsing moved to include/net_parse.hpp. Up to 12 program slots. Built-in Browser is the fallback.

## 0.66.27
- Moki Studio is now a program outside the kernel (apps/user/studio_app.cpp, C:\APPS\STUDIO.APP, slot 8; the same apps/studio/studio.inc compiled with ST_PROGRAM). New kernel services in kernel/stp.inc: calls 44-49 memory (one page, a run of pages, free, DMA page for the sound card), 50-52 sound card registers/find/settings, 53-55 mkdir/remove/B: free space, 10 clock. The Studio slot may hold 256 MB and a call may take 60 s (kernel/userland.inc). The built-in Studio is the fallback. Host test tests/studio_app_host.cpp runs the program against a simulated AC'97 card.

## 0.66.26
- The Player is now a program outside the kernel (apps/user/player_app.cpp, C:\APPS\PLAYER.APP, slot 7). The sound driver stays in the kernel; new calls 38 snd_play, 39 snd_ctl, 40 snd_status, 41 snd_format, 42 music_root, 43 set_clip (kernel/plp.inc). The built-in Player is the fallback. The program stays loaded while music plays with the window closed.

## 0.66.25
- Right-click menus for the Wordsmith and Bookkeeper programs (the program fills the list in its mail page, event 13; the chosen item comes back as event 14). In Wordsmith a misspelled word gets its suggestions, Ignore All and Add to Dictionary. kernel/ctx_tuey.inc and kernel/ctx_book.inc are now shared between the kernel and the programs. Red underline stays when you click inside a word.

## 0.66.24
- Fix: Wordsmith spell check live underline and autocorrect started switched off (a program does not run global initialisers); sp_start now switches them on. Host test now starts with them off.

## 0.66.23
- Fix: the kernel now answers call 37 (word list), so Wordsmith spell check and autocorrect work (0.66.22 showed "no word list").
- The version shown in the Console, About, Settings and by Ruth comes from the build (include/version.hpp, written by scripts/build.py from VERSION). It had been stuck at 0.66.11.

## 0.66.22
- Wordsmith spell check (red underline, F7 Spelling window, Tools menu, own word list C:\APPS\WORDSMITH.DIC) and autocorrect (include/spell.hpp, kernel/spell.inc, assets/dict/english.bin from the SCOWL English list by scripts/make_dict.py; call 37 dict_copy).

## 0.66.21
- Bookkeeper switch-over: icon, taskbar button, Start menu and double-clicking a sheet open the Bookkeeper program (built-in Bookkeeper remains as fallback and for Ruth).

## 0.66.20
- Double-clicking BOOKKEEPER.APP, WORDSMITH.APP or EDIT.APP in Files starts the program.

## 0.66.19
- Bookkeeper program (apps/user/bookkeeper_app.cpp, slot 6): the same window code as the built-in Bookkeeper (kernel/book.inc, BK_PROGRAM) running outside the kernel. Opens with APP BOOKKEEPER [path] or BOOKKEEPER.APP; APP INSTALL installs it. Printing borrows the file buffer and window picture. Print notes now go only to the program that printed. Not yet switched over.

## 0.66.18
- Wordsmith switch-over: icon, taskbar button, Start menu and double-clicking a document open the Wordsmith program (built-in Wordsmith remains as fallback and for Ruth).

## 0.66.17
- Wordsmith program stage 3: printing (calls 31-34; the program makes the PDF, the kernel sends it), styled clipboard kept by the kernel (calls 35-36, shared with the built-in Wordsmith), blinking cursor (tick event).

## 0.66.16
- Fixes the Wordsmith program crash (its mail address was wrong); build checks it; crash message shows address; WORDSMITH.APP typed in a folder opens it.

## 0.66.15
- Fixes a build error in 0.66.14 (kernel/ws.inc: missing brackets in a condition).

## 0.66.14 Wordsmith program, stage 2
- Wordsmith as a program outside the kernel (stage 2): apps/user/wordsmith_app.cpp compiles the same window code (kernel/tuey.inc, WS_PROGRAM) and runs in program slot 5; open with APP WORDSMITH; kernel/ws.inc is its window. Print and styled clipboard come in later stages.

## 0.66.13
- Call 30: a program can copy the document fonts into its own memory (stage 1 of moving Wordsmith out of the kernel).

## 0.66.12
- File service for programs outside the kernel (calls 20 to 29: stat, list, read, write, recent files, errors, full path) on C:, B: and Z:; rules in include/progfs.hpp with tests; 8 program slots.

## 0.66.11 Programs can be up to 256 MB

- kernel/userland.inc: the message page moved from 1 MB to 256 MB above a program's start (mail_off); programs built for the old place still get the page there while they are under 1 MB (old_mail_off); a program may own 16384 pages (64 MB); the loader accepts 16000 pages.
- apps/user/sys.h and the build lines (scripts/build.py, test-ruth.sh): new MAIL_ADDR values 0x8010000000, 0x10010000000, 0x18010000000, 0x20010000000.
- tests/elf_loader.cpp uses the new limit. Solitaire's PANEL_PX back to 190x220.

## 0.66.10 Fix: Solitaire did not load

- apps/user/solitaire_app.cpp: PANEL_PX 190x220 -> 120x140 (a program must end below its mail page, 1 MB above its start; 0.66.9 was 1.8 MB).
- tests/elf_loader.cpp now uses the kernel's real limit (lo + 0x100000).
- Note for the larger programs (Wordsmith and others): the mail page address has to move higher before they can have more than about 1 MB.

## 0.66.9 The window canvas (system call 17)

- include/blit.hpp: copy a program's picture (0xAARRGGBB; alpha 255 solid, 0 skip, between = blend) into its window, clipped. tests/blit.cpp.
- kernel/calc.inc prog_blit + call 17 (also for Solitaire and Edit); apps/user/sys.h SYS_BLIT and UBlit.
- Programs may own 4096 pages (16 MB, was 768) and the ELF loader accepts 3000 pages (was 320).
- apps/user/solitaire_app.cpp: the 12 court card panels are drawn once into pictures and shown with one call each; falls back to boxes if the call is refused. tests/solitaire_faces.cpp checks both ways give the same picture.

## 0.66.8 Solitaire: a card can come back down from its pile

- include/solitaire.hpp move_from_foundation; apps/user/solitaire_app.cpp: pick/drag/click a pile's top card (sel_kind 3) onto a column; the pile shows the card under it while dragging; no auto-finish right after. tests/solitaire.cpp and solitaire_app_host.cpp check it.

## 0.66.7 Navigator: a .wav opens in the Player

- kernel/desktop.inc open_item: a .wav goes to player_open_file; kernel/player.inc player_open_file shows the song's folder, selects the song and plays it (queue = that folder's songs; plays it alone if the folder list is full; B: is refused with a note). tests/player_gui.cpp checks it.

## 0.66.6 Faster saving to Z:

- third_party/lwip-port/include/lwipopts.h: TCP_SND_BUF 16 -> 48 segments (a 64 KB SMB write fits at once).
- kernel/smb_shell.inc: Link::send calls tcp_output after every tcp_write and waits for 2 segments of room, not 1 byte.
- apps/studio/studio.inc: opening a song says how long it took.

## 0.66.5 Player: no click when songs change

- kernel/hda.inc: pl_fade_out (10 ms ramp of the ring ahead of the play position, then stop), fade-in over the first 20 ms of a track, fade-in on resume.

## 0.66.4 Moki Studio: loudness gauge in Mix down

- Mix down measures the whole mix when it opens (integrated LUFS + peak) and shows a number, a gauge with the target line and a verdict, with Measure, Match loudness and Target buttons (apps/studio/mastering.inc, studio.inc). tests/studio_gui.cpp checks it.

## 0.66.3 Solitaire: bigger, more detailed court cards

- Figures are 48x32 squares (were 24x20), joined into rectangles once and kept, in a larger panel (12% side and 18% top margins).

## 0.66.2 Solitaire: new King, Queen and Jack

- Original 24x20 figures drawn from a small table (mirrored halves, automatic outline, per-suit robe colours); tests/solitaire_faces.cpp draws all twelve court cards.

## 0.66.1 Edit moved out of the kernel

- Edit is now apps/user/edit_app.cpp, loaded from C:\APPS\EDIT.APP (built-in copy as fallback); kernel/edit.inc is only its window and file calls.
- New program calls: file_read, file_write (drive C:), quit, window title, monospace text, error text. Fourth program slot (procs[3]); program size limit raised to 320 pages.
- tests/edit_app_host.cpp tests the program on the host with a fake disk.

## 0.66.0 Edit: a text editor started with EDIT [file]

- New Edit window (kernel/edit.inc, include/editbuf.hpp, tests/editbuf.cpp): cursor, selection, mouse, undo/redo, find, go to line, clipboard, auto-indent, line numbers; drive C: files up to 128 KB.

## 0.65.7 Solitaire: professional polish

## 0.65.6 Solitaire: drag and drop, scalable window

## 0.65.5 Solitaire: hints, undo, draw three, six card backs, new look

## 0.65.4 Background program waits while you use the desktop

## 0.65.3 Time slices: background program

- Slot 3 background program paused/resumed by the timer; APP BG START/STATUS/STOP.

## 0.65.2 Timer stops runaway programs

- Programs run with interrupts on; 3 second deadline per call; APP TEST 4 loops forever to prove it.

## 0.65.1 Timer tick counter (counts only)

- PIT 100 Hz, IRQ 0 only, TICKS command.

## 0.65.0 Solitaire, two programs at once

- Klondike Solitaire as a program (C:\GAMES\SOLITAIRE.APP), own window, second memory slot; APP INSTALL writes both programs.

## 0.64.4 Navigator opens CALC.APP

## 0.64.3 Type NAME.APP to run a program

## 0.64.2 Calculator loads from C:\APPS

- APP INSTALL writes C:\APPS\CALC.APP; APP CALC uses the file first, built-in copy as fallback.

## 0.64.1 Calculator as a program (APP CALC)

## 0.64.0 Programs outside the kernel (test)

- APP command, ring 3, int 0x80 gate, ELF loader, built-in test program.

## 0.63.6 Navigator Move and folders, faster disk

## 0.63.5 Studio opens songs from Z:

## 0.63.4 Studio drive letter shows the folder list

## 0.63.3 Backspace in YES prompts

## 0.63.2 GROW diagnostics

- GROW prints the drive error and offers the readable size.

## 0.63.1 Studio Save As on Z:

- Typing Z:\name in Save As saves the song in Z:\STUDIO.

## 0.63.0 Bigger drive C:

- GROW command enlarges JoeFS in place to the whole partition (max 20 GiB). Control Panel, FREE, TOTAL, CHECKDISK follow the new size.

## 0.62.7 Studio File menu, bigger buttons

- File menu (New, Open, Save, Save As, Close); buttons grow to fill the row; Mix: 16/24/32-bit button next to Mix down.

## 0.62.6 Studio on Z:, volume

- Studio reads, writes, lists and makes folders on Z:; unknown drive letters are refused; Vol button (starts at 40%); honest save message for C: and Z:.

## 0.62.5 Studio Sound button

- Moki Studio has its own Sound button (Auto, Speaker, Phones) when it plays through the laptop's HDA chip. Minimum Studio window width 1000.

## 0.62.4 Mix down makes its folder

- Studio Mix down creates a missing folder (C:, B: or Z:) instead of failing.

## 0.62.3 Navigator on Z:

- On Z: (the Dell), right-click Copy and Rename (move) were greyed out. They now work for files.

## 0.62.2 Navigator copy and move

- Copy and Rename in Moki Navigator accept a full place (X:\\FOLDER\\ or X:\\FOLDER\\NAME) to copy or move a file between C:, B: and Z:. Copy and Rename now also work on Z:.

## 0.62.1 Studio plays on the laptop

- Moki Studio plays through the laptop's HDA sound chip when there is no AC'97 chip (a small wrapper makes HDA look like AC'97 to Studio's driver). Recording is not available on HDA yet and says so.
- Version text now 0.62.1.

## 0.62.0 Studio merged in

- Moki Studio 0.35.0 (multitrack recorder, mastering, drum machine, 16/24/32-bit Mix down) is now part of MOKI 64: Start menu -> Moki Studio.
- Studio's sound I/O is the AC'97 chip (QEMU only); the laptop's HDA chip is not wired to Studio yet. Editing, mastering and Mix down work everywhere.
- Version text fixed: VER, About, Ruth and the Control Panel now say 0.62.0 (they were stuck at 0.29.2).
- Windows host build now includes the outline header Wordsmith needs.

## 0.61.0 Desktop icons, the logo, Z: at startup

- The logo double-click shows Ruth's dedication again. The quote of the day is no longer used (kernel/quote.inc stays in the folder, but is not built in).
- Wordsmith and Bookkeeper can be dragged from the Start menu onto the desktop and moved like Calculator, Ruth and the others (drag to move, double-click to open, drag onto the taskbar to remove).
- Z: connects by itself after login when a Dell login was saved with SMB SAVE. It waits up to 6 seconds for the network (any key skips) and 3 seconds for the Dell, so a missing Dell never holds up the start. The current drive stays C:. With no saved login, nothing changes. UNVERIFIED on real hardware.

## 0.60.4 32-bit sound

- PLAY and the Player now play 32-bit WAV files, both whole-number (PCM) and 32-bit floating point. Samples are still turned into 16 bits for the sound chip (done with whole-number arithmetic only; checked against real float values by tests/wavconv.cpp). The Player shows "32-bit float" when it is one. UNVERIFIED on real hardware.

## 0.60.3 Stereo check

- The Player shows what the song is (Stereo or Mono, sample rate, bits) under its name.
- `HDA TONE L` / `HDA TONE R` play the test tone in the left or right ear only (`HDA TONE HP L` for the headphones), to tell whether the sound path keeps left and right apart.

## 0.60.2 Player: Sound button

- A Sound button at the top right of the Player cycles Auto, Speaker and Headphones. Auto uses the jack-detect check (which did not notice the headphones on the IdeaPad); the other two force the output. A song that is playing starts again on the new output. UNVERIFIED on real hardware.
- Still to look at: why Auto does not see the headphones.

## 0.60.1 Build fix

- 0.60.0 did not build (a Start menu line clashed with the new Player). Fixed; the kernel now compiles cleanly. Nothing else changed.

## 0.60.0 The Player window

- New window, Start menu -> Player. Three tabs: My Music (C:\USERS\<name>\MUSIC), Shared Music (C:\SHARED\MUSIC) and The Dell (Z:). Shows folders and .wav files only; double-click a folder to open it, Up to go back. Double-click a song to play it; the songs in that folder become the playlist, and the next one starts by itself.
- Play/Pause, Stop, Prev (a few seconds into a song it restarts the song), Next, a progress bar with the time, and a volume slider (it turns the sound chip's own volume, so it answers at once). Volume also with + and - keys.
- The music is no longer tied to the window: closing the window leaves it playing; opening the Player again shows what is playing. It stops when you leave the desktop (Exit to Console, log out).
- Under the hood the PLAY command and the window now share one non-blocking engine (hdax::pl_* in kernel/hda.inc): the sound ring is refilled in small pieces from the desktop loop, so the screen stays alive while music plays. PLAY works as before.
- Not yet: seeking inside a song, MP3, shuffle. Starting a song from the Dell can pause the screen for a second while the first half-minute-ish of buffer is read.
- The Start menu has one more row (the Player), so Control Panel moved down one place.
- UNVERIFIED on real hardware. Host test: tests/player_gui.cpp (44 checks, with a fake sound engine).

## 0.59.0 Sound, step 3: PLAY a WAV file

- New Console command `PLAY file.wav` (from C: or from the Dell's Z:). It reads the file as it plays, so a long file starts at once. Esc (or Q) stops it. 8, 16 and 24 bit PCM, mono or stereo, 8000 to 96000 Hz where the chip can make the rate (44100 and 48000 both work). It plays on the headphones if they are plugged in, otherwise on the speaker; `PLAY file.wav HP` or `PLAY file.wav SPEAKER` forces one. Any account may use it.
- Not yet: pause, volume, MP3, and a player window. Long gaps in the network can make a stutter.
- UNVERIFIED on real hardware.

## 0.58.0 Sound, step 2: a test tone

- New Console command `HDA TONE`: plays a steady 375 Hz tone for two seconds through the built-in speaker, and says whether the sound data was actually moving. `HDA TONE HP` uses the headphone jack. It follows the connections from the speaker pin back to an output converter, switches each step on, and runs one output stream. Needs OPERATOR or ADMIN.
- The first run on the Realtek ALC257 may stay silent: some laptops need a vendor-specific switch for the speaker amplifier. If so, the "sound data was moving" line tells us which half is working.
- UNVERIFIED on real hardware.

## 0.57.0 Sound, step 1: HDA

- New Console command `HDA` (also `SOUND`): finds the laptop's High Definition Audio controller (the AMD one for the speakers and headphone jack; `HDA 2` looks at the HDMI one), resets it, asks the audio chip who it is, and lists its output converters and pins (speaker, headphone). Plays nothing, changes no settings. Needs OPERATOR or ADMIN.
- The next version will play a test tone through the speaker path this shows.
- UNVERIFIED on real hardware.

## 0.56.2 Quote of the day in a box

- Double-clicking the MOKI 64 logo shows a box with the quote of the day and its author. MOKI cannot open https:// sites on the laptop, so the Dell fetches the quote (from ZenQuotes) and MOKI asks it at http://192.168.1.217:8080/quote.txt.
- The Dell needs the new pantry server.py (included as pantry-server-with-quote.py; see PANTRY-QUOTE.md). If the Dell is off, the box says so.
- UNVERIFIED on real hardware.

## 0.56.1 Logo opens the quote of the day

- Double-clicking the MOKI 64 logo on the desktop now opens the Browser on https://www.brainyquote.com/quote_of_the_day (it used to show Ruth's dedication).
- Ruth's dedication moved to Control Panel, About This PC.
- UNVERIFIED on real hardware (the Browser must be online; the site may not display well without CSS support).

## 0.56.0 Permissions by level

- ADMIN only (Console): FORMAT, CHECKDISK, SPARE, ATTRIB, RETENTION, PERF, and the ACCOUNT changes.
- OPERATOR or ADMIN: WIFI, AIC, USB, SMB, PRINTER, NETSCAN, DISKS, DISKINFO, PARTITIONS, PCI, NICINFO, LEDS, TOUCHPAD, the My Network window, and changing files on Z: (the Dell). A USER can still read Z:.
- A USER who types one of these is told so. MOKI before the command runs it once with the admin password.
- Everyone can still use Wordsmith, Bookkeeper, Calculator, Ruth, Browser, Files, Control Panel, and the everyday Console commands (DIR, TYPE, COPY, PING...).
- Shutdown and restart are not restricted.
- UNVERIFIED on real hardware.

## 0.55.2 Network starts before the login

- 0.55.0/0.55.1 started Wi-Fi only after you logged in, so the card sat waiting and could fail to join. Wi-Fi now starts first, then the login window appears.
- UNVERIFIED on real hardware.

## 0.55.1 Login window

- At start the login is a window on the desktop: your names are listed, click one, type the password (shown as stars), press Enter or click Log In. Up/Down also pick a name. Wrong password waits a moment and says so.
- F2 or the "Forgot password?" link runs the recovery-key steps in text; F3 switches to the plain text login. First-time setup is still in text.
- In "console" boot mode the text login is used as before.
- UNVERIFIED on real hardware (mouse clicks in the window are untested; the keyboard path is tested on the host).

## 0.55.0 User accounts

- MOKI 64 now asks for a name and password at every start. The first time, it has you make the first account (an ADMIN) and shows a 12-digit RECOVERY KEY once. Type RECOVER as the name at the login if every admin password is forgotten.
- Three levels: USER (own files and C:\\SHARED; can read the system folder), OPERATOR (can also change C:\\SYSTEM), ADMIN (everything, including accounts). Passwords are stored as PBKDF2-HMAC-SHA256 with a salt, in C:\\SYSTEM\\USERS.TXT (admin-only; USERS.BAK is a backup).
- Each account has a home folder C:\\USERS\\NAME with DOCUMENTS, PHOTOS and MUSIC. Other people cannot open it; admins can. C:\\SHARED\\PHOTOS and C:\\SHARED\\MUSIC are for everyone. C:\\DOCS stays shared.
- Settings, desktop, recent files, command history, Ruth's settings and lexicon, and the search path are now per person (in the home folder). The first admin keeps the old ones.
- Console commands: WHOAMI, ACCOUNT (LIST, ADD, REMOVE, LEVEL, PASSWORD, KEY), MOKI command (runs one command with admin powers after the admin password), LOGOUT.
- Control Panel has an Accounts page (read-only; use ACCOUNT in the Console to change things).
- The file system checks the rules on every open, create, change, delete, rename and copy of drive C:. Z: and B: are not checked yet.
- Not in this version: per-program permissions (second round); adding people from the Control Panel; logging out from inside the desktop (restart instead).
- UNVERIFIED on real hardware. Tested with 67 checks on the rules, 42 on the login screen with a scripted keyboard, and the existing suites.

## 0.54.0 Outline numbering in Wordsmith

- New Format menu items: Outline Numbering (turns outline mode on or off and numbers the current line), Decimal Outline Style (switches between I. A. 1. a. (1) (a) and 1. 1.1 1.1.1), Renumber Outline, Remove Outline Numbers.
- With outline mode on: Enter starts the next numbered item, Tab moves an item in one level, Shift+Tab moves it out, Backspace at the start of an item's text moves it out or takes the number off. Enter on an empty item moves it out, or ends the list at the top level.
- Numbers stay right when you insert or delete items. Each change is one Undo step. The numbers are ordinary text and tabs, so the file format is unchanged.
- Limit: a long item that wraps does not hang-indent under its text yet.

## 0.53.0 Desktop shortcut icons

- Drag a program from the Start menu onto the desktop and let go: it leaves an icon there (Files, Calculator, Ruth, Console, Browser, My Network, Control Panel; Wordsmith and Bookkeeper already have theirs). Double-click opens it, drag moves it, drag it onto the taskbar to remove it. Up to 12, kept in C:\SYSTEM\DESKTOP.TXT.
- A click on a Start menu item now opens it when you let go of the button, not when you press (so a drag can start).

## 0.52.5 Drives in Open/Save

- Wordsmith and Bookkeeper Open/Save dialogs now show the other drives (C:\, Z:\ when the Dell is connected, B:\ when a disk is attached) as folders at the top of each drive's root, so you can click Z:\ instead of typing it.

## 0.52.4 Navigator folder list fix

- 0.52.3 hid the B: row but still placed Z: in slot 3, leaving stale rows (for example BASIC) in the Folders list. Rows now go in the next free slot.

## 0.52.3 No phantom B: row

- Navigator only lists B: when an exchange disk is really attached. (B: is a legacy IDE disk that exists in the QEMU test setup; the IdeaPad has none, so B: never had anything behind it.)

## 0.52.2 Z: label in Navigator

- The Folders list in Navigator called the Dell drive "B: FAT32". It now says "Z: Dell".

## 0.52.1 SMB MOUNT Z: works again

- 0.52.0 refused every SMB MOUNT that had Z: in it ("ONLY Z: IS FOR THE DELL"). Fixed. The test suite now types the whole command, with and without the Z:, and with a wrong letter.

## 0.52.0 Z: in Navigator, Wordsmith and Bookkeeper; saved Dell login

- Navigator (the Files window) lists Z: next to C: and B: once it is mounted; folders open, files open in Wordsmith or Bookkeeper, New Folder and Delete work, Properties shows what the Dell tells us. Press Z in the window to jump to Z:. Rename and Copy are not there yet on Z:.
- Wordsmith and Bookkeeper: Open and Save dialogs browse and save on Z: (type Z:\ in the name box to get there, like B:\).
- SMB SAVE keeps the Dell login (host, share, user, and a scrambled fingerprint of the password, never the password) in a hidden system file, /SMB.KEY, tied to this computer. SMB MOUNT with nothing after it logs in with it. SMB FORGET erases it.
- Not done: automatic mount at boot (the network is not always up yet), rename/copy/move on Z:.

## 0.51.1 The prompt shows Z:

- When Z: is the current drive the prompt reads Z:\folder> (it still said C:). C: or B: brings the old prompt back.

## 0.51.0 Z: the Dell as a drive letter

- SMB MOUNT Z: HOST SHARE [USER] logs in and makes the share drive Z: (SMB CONNECT does the same). SMB UNMOUNT ends it.
- On Z: the ordinary commands work: DIR Z:, DIR Z:*.TXT, Z: (make it the current drive), C: (back), CD (including CD ..), TYPE, COPY Z:file C:file, COPY C:file Z:file (into a folder too), DELETE, MD, RD. DRIVE lists Z:.
- No more 4 MB limit: files go in pieces both ways (tested with 5 MB). A broken download leaves the C: file as it was.
- Not yet on Z:: REN, MOVE, WRITE/APPEND/TOUCH, Z:-to-Z: copy, and Navigator / File Manager / Wordsmith / Bookkeeper.
- Share names with spaces need quotes: SMB MOUNT Z: 192.168.1.50 "Moki Studio" joe

## 0.50.0 Browser: fix a freeze on pages with a lone "&"

- FOUND THE BROWSER HANG. A page containing "&" followed by a space or a symbol (such as "R & D" or "News & Weather") sent the page reader into a loop of about 4 billion steps. The whole computer stood still, mouse included. Fixed in include/html.hpp.
- New test: 20,000 randomly damaged pages are read and laid out on every test run; any page that takes more than 5 seconds fails the test. It found this bug in under 500 pages.
- No other change.

## 0.49.0 LS: a coloured file list

- New command LS (like Unix ls): names in columns, in colour: blue folders, green programs (EXE COM BAT MOK SH), dark grey hidden, magenta system, yellow read-only. Works in the full-screen console and in the Console window.
- LS -L long list (attributes D R H S A, date, size, name); LS -A also shows hidden and system files; LS -1 one name per line. DIR's switches work too (LS /S, LS /O:-S). LS /? shows the list.
- DIR is unchanged. DIR /? no longer says C: has no attributes.

## 0.48.0 SMB: files on the Dell (Samba / Windows sharing)

- New command SMB: SMB CONNECT host share [user], then SMB DIR, CD, TYPE, GET, PUT, MD, DEL, RD, DISCONNECT. SMB 2.0.2 / 2.1, NTLMv2 login, signing when the server asks. The password is typed as stars and never kept.
- Share names with spaces need quotes: SMB CONNECT 192.168.1.50 "Moki Studio" joe
- Limits: 4 MB per file; not a drive letter yet; a server that allows only SMB 3 will refuse.
- Tested against my own SMB server over the real network stack; NOT yet tried on a real Samba. UNVERIFIED.

## 0.47.0 Restart and Shut Down on the desktop

- The start menu has Restart and Shut Down. The first click arms the item ("Click again to confirm"); the second does it. Same saving as the console commands (command history, disk flush); if saving fails it says so and does nothing. Very small screens get tighter menu rows so the longer menu still fits.
- UNVERIFIED on real hardware.

## 0.46.0 Disk safety: CHECKDISK switches, file attributes, spare copies

- **CHECKDISK** now takes switches: `/F` fix (rewrites a damaged superblock or snapshot from the good one, asks first, never touches file contents), `/V` list every file with attributes and disk location, `/R` read every block in use and report unreadable ones, `/S` check the spare copies of system files (with `/F` put damaged or lost ones back), `/?` help. With no switch the output is the same as before.
- **ATTRIB** for C: files and folders: R read-only, H hidden, S system, A archive. `ATTRIB +R name`, `-R`, `/H` as well as `+H`, patterns like `*.TXT`, `/T` for everything inside a folder, `ATTRIB name` to look. Read-only and system items cannot be changed, deleted, renamed or overwritten (by any program, not just the console) until the attribute is removed. Hidden and system items are left out of DIR (DIR /A shows them) and out of the file manager lists. The attributes sit in spare bytes of the entry, so older versions ignore them and no disk format change is needed.
- **Spare copies**: `ATTRIB +S name` makes a system file and stores a spare copy plus its CRC in a hidden read-only SPARE folder. At every start MOKI 64 checks all system files and puts back any file that is damaged or missing (and remakes a damaged spare); it says something only if it had to repair or could not. `SPARE` checks, `SPARE FIX` repairs. `ATTRIB -S name` drops the spare so the file can be changed; `+S` again takes a new one. The saved Wi-Fi key is now a hidden system file with a spare. A spare protects against a damaged or deleted file, not a dead disk.
- Overwriting a file with WRITE, COPY or a program save now keeps its attributes and creation date.
- Tests: tests/attrib.cpp, tests/attrib_shell.cpp (through the real command line). UNVERIFIED on real hardware.

## 0.45.0 Wi-Fi starts by itself at boot

- After a good `AIC JOIN` MOKI offers to save the network. Only the 32-byte network key made from the password is kept (never the password), scrambled with a key made from this computer's disk and CPU, in /WIFI.KEY on the MOKI64 partition. It hides the key from a casual look and from a copy moved to another computer; it cannot stop someone holding this laptop who knows MOKI's code.
- At boot, if a network is saved and the card is plugged in, MOKI does USB SWITCH, wakes the card, scans and joins by itself (all with time-outs; about half a minute at worst; a plugged-in cable wins; nothing happens without the card). New: `WIFI START` (same job on demand, or the whole interactive path if nothing is saved) and `WIFI FORGET` (erases the saved key).
- New kernel/wifikey.inc with host tests (round trip, other computer, damage, key not in the clear).
- UNVERIFIED on real hardware.

## 0.44.1 Wi-Fi: open the right station for data

- 0.44.0 joined the network but got no address. The "open the data port" message (and the station-info message) were copied from Linux's recording with station number 1; the card gave MOKI station 0, so the port was opened for the wrong station. Both messages now use the station number the card actually returned.
- The DHCP time-out message now also prints counters (frames sent / failed, card transfers received, frames queued / dropped) so a send problem and a receive problem can be told apart. Same counters on a failed wait only.
- UNVERIFIED on real hardware.

## 0.31.0 Drive C on a real drive: the MOKI64 partition

- If a GPT partition named MOKI64 (at least 128 MiB) exists on the SATA drive, MOKI 64 uses its first 128 MiB as drive C
  (JoeFS 64). Every write is checked against that window in the driver. SHUTDOWN flushes the drive. See DRIVE-C-0.31.0.md.

## 0.30.2 PARTITIONS: show the drive's partition table

- New Console command `PARTITIONS` (`PARTS`) reads the first sectors of each SATA drive and lists its GPT or MBR
  partitions, checking checksums. Read-only. See PARTITIONS-0.30.2.md.

## 0.30.1 DISKINFO: ask the SATA drive who it is

- New Console command `DISKINFO` sends ATA IDENTIFY DEVICE to each SATA drive and shows model, size and kind.
  Reads nothing stored on the drive, writes nothing. See DISKINFO-0.30.1.md.

## 0.30.0 DISKS: a read-only look at storage controllers

- New Console command `DISKS` lists SATA (AHCI) and NVMe controllers and what they report. Reads status registers only;
  no drive is read or written. See DISKS-LOOK-0.30.0.md.

## 0.29.3 USB starts by itself; SHUTDOWN and REBOOT on real hardware

- The USB driver starts silently at boot, so a USB mouse works without typing USB. It can never stop boot.
- SHUTDOWN now powers off real computers through ACPI (QEMU still works); new REBOOT command. See USB-AUTO-POWER-0.29.3.md.

## 0.28.11 - Ruth explains MOKI 64
- "Ruth, explain MOKI 64" / "explain the operating system" / "tell me everything about MOKI 64": Ruth tells the story
  of the system (author, programs, drives, networking, how it works, how to run it, keys, name), one topic or all.
- Also "who made MOKI 64", "explain Wordsmith/Bookkeeper/Navigator/the Console/the Browser/Ruth", and more.
- New file include/ruth_about.hpp holds the text. Added to Ruth's help tips. See RUTH-EXPLAINS-0.28.11.md.

## 0.28.1 Search path, and Ruth opens files by type

- **Ruth knows file types.** "Ruth, open guitars.bks" opens Bookkeeper with GUITARS.BKS; no folder
  needed. Spoken, "guitars dot bks", "guitars dot b k s" and "guitars bks" all work. .BKS and .CSV
  go to Bookkeeper, .TUI and .TXT to Wordsmith, .HTM and .HTML to the Browser. She says which
  ("Opening GUITARS.BKS in Bookkeeper.").
- **A search path**, like PATH in DOS: up to 8 folders, searched in order, for a file named
  without its folder. Ruth looks there first, then anywhere on C: and B:. If two files elsewhere
  have the same name she lists them and asks which. "Open guitars" (no type) also takes a
  GUITARS file from the search path first. The usual path is C:\DOCS, C:\DOCS\TUEY and C:\.
  It is kept in C:\SYSTEM\PATH.TXT.
  - **Control Panel > Search Path:** the folders in order, marked "(not there)" when missing.
    Click one, then Move Up, Move Down or Remove (or press Delete). Type a folder and press
    Enter or Add. Defaults puts back the usual three.
  - **Console:** `PATH` shows it; `PATH C:\DOCS;C:\MUSIC;B:\` sets it; `PATH ;` empties it;
    `PATH /D` puts back the usual folders. `HELP PATH`.
  - **Ruth:** "what's my search path?", "add the guitars folder to my search path" (she finds
    the folder by name), "add C:\MUSIC to my search path" (typed), "remove music from my search
    path", "reset my search path", "clear my search path", "open search path settings".
- **Open boxes:** in Wordsmith and Bookkeeper, a name typed alone that is not in the folder shown
  is looked for in the search path too.

## 0.28.0 Bookkeeper columns, tabs, Copy Format and recent files

- **Several columns at once.** Select columns (click a letter, then Shift+click or drag across the
  letters), then drag the border of any of them: all the selected columns take the new width
  together, as one undo step. Double-clicking the border fits each selected column to its contents.
  The status bar shows the width while you drag.
- **Column Width dialog:** right-click a column letter (or a cell) and choose Column Width..., or
  Format > Column Width..., or press **Ctrl+W**. Type the width in pixels (12 to 600; the standard
  is 88) and press Enter; Up/Down change it by 1, PgUp/PgDn by 10. It sets every selected column
  (for a block of cells, the columns it covers). Format > AutoFit Column Width fits them.
- **Tabs inside a cell:** **Ctrl+Tab** puts a tab in the cell being typed. When you are editing
  inside a cell (F2, a double-click or a click in the formula bar), plain Tab does too; while
  typing a new entry, Tab still moves to the next cell. Tab stops are every 48 pixels from the
  start of the text, so short words line up from row to row. Tabs are kept in .BKS and CSV files,
  printed as spaces, and turned into spaces when copied out to other programs. Formulas never hold one.
- **Copy Format / Paste Format:** the brush button on the toolbar, Edit > Copy Format, the
  right-click menu or **Ctrl+Shift+C** copies the formats of the selection (font, size, bold,
  colours, number format, alignment). Then drag over the cells to give them to, or select them with
  the keyboard and press Enter; Esc (or the brush again) cancels. **Ctrl+Shift+V** (Paste Format)
  gives the same formats to the selection again at any time. A block of formats repeats to fill;
  whole columns also pass on their widths. Contents are never changed, and Ctrl+Z undoes it.
- **Recent files:** Wordsmith's and Bookkeeper's File menus list the three files opened or saved
  most recently, above New. Click one, or press its number while the File menu is open (Alt+F, 1).
  Unsaved changes are asked about first; a file that is gone is taken off the list with a message.
  The lists are kept in C:\SYSTEM\RECENT.TXT, written half a second after a change.
- Fixed: Bookkeeper's Format menu stopped three items short, so Text Color, Fill Color and Clear
  Formats never appeared on it.
- The toolbar gaps are a little narrower to make room for the brush.

## 0.27.0 Ruth

- **Ruth, MOKI 64's assistant**, named for Ruth, who designed the MOKI 64 logo. Open her with
  Ctrl+Space, the Ruth button on the taskbar or the start menu, or type `RUTH ...` in the Console.
  - "Take a letter (to John Smith)": Wordsmith opens with the date and greeting and she takes
    dictation ("comma", "new paragraph", "scratch that", "sign it Joe", "that's all"), then
    "save it as Smith letter", "save it on drive B", "print it", "read it back". Memos too.
  - "Show the documents I created on November 3rd", "what did I work on last week?", "find
    letters that mention the water bill", then "open number 2" or click one.
  - Opens and closes programs, files and folders by name; does sums ("15 percent of 80"); tells
    the time and date; reminders and timers that pop up on time; notes in C:\DOCS\NOTES.TXT;
    web searches through FrogFind; backs up documents to a dated folder on B:; free space.
  - A **Voice button** in her window: green VOICE ON / grey VOICE OFF. It sinks in while held and
    switches when let go (Ctrl+M, "voice off" and "voice on" too). With it off she neither
    listens nor speaks. Her Ask button sinks in the same way.
  - She speaks with a **woman's voice**: Piper's "Amy" (`python3 scripts/ruth_helper.py get-voice`),
    else macOS Samantha, espeak-ng's female voice or spd-say female1.
  - **Ruth remembers** (C:\SYSTEM\RUTH.TXT): the Voice button, your name, your return address,
    how fast she speaks, how long she waits, and reminders (missed ones pop up at start).
  - **Control Panel > Ruth**: those settings in one page ("open your settings" also opens it).
    Letters start with your return address. "My name is ..." sets the name she signs with.
  - **Quicker**: a half-second pause ends a sentence (adjustable), faster speech recognition
    with a warm-up at start, speech starts after the first sentence, a chime instead of
    "Yes?", a brisker speaking speed, and timings shown in the run.sh terminal and by
    `ruth_helper.py check`.
  - **A bigger vocabulary**: unit conversions (length, weight, kitchen measures, temperature,
    speed), days until and dates of holidays ("how many days until Christmas?", "when is
    Easter?"), dates ahead and behind, "how long until 5 pm?", tips and splitting a bill, word
    counts, inserting the date, time, your name or address (also while dictating), jokes, coin
    flips, dice, random numbers, your name and address, version and IP address, definitions,
    and "shall I look it up?" (yes / no) for questions she can't answer.
  - **Fixes from the first try on a real microphone:** after she answers, a reply needs no "Ruth"
    for a few seconds (so "yes" to "Shall I look it up?" works); sentences that did not start
    with "Ruth" are shown at the top of her window instead of being dropped silently; Control
    Panel > Ruth can turn off waiting for "Ruth"; "Roof"/"Root" count as "Ruth"; looser yes and
    no ("yes, please look it up"); Amy's voice lives in ~/.local/share/piper-voices (and is moved
    there from older MOKI 64 folders) so new versions keep her; Ruth says hello when she is ready.
  - **Conversation fixes**: after she answers, a reply needs no "Ruth" for a few seconds (12 when
    she asked a question), so "Shall I look it up?" – "Yes, please" works; looser yes and no;
    "Roof"/"Root" heard for "Ruth" count; what she ignored is shown in her window; Control Panel
    option to act without "Ruth"; she always starts with her voice on and says hello; her window
    says why when Amy's voice cannot be used; sudo no longer hides the installed packages.
  - Voice: run.sh starts scripts/ruth_helper.py, which listens for "Ruth" (faster-whisper or
    vosk) and speaks her answers (say, espeak-ng or piper). All optional: typing always works.
    `python3 scripts/ruth_helper.py tell "..."` sends her a sentence without a microphone.
  - See RUTH-0.27.0.md.
- **Dialog buttons press in.** Every dialog button (message boxes, Files, Wordsmith, Bookkeeper,
  New Folder, the taskbar buttons) sinks in while the mouse button is held on it and acts when
  it is let go on it; slide off to change your mind. (kernel/press.inc)
- **Faster saving.** The disk driver moves a whole 4 KB block per command (READ/WRITE MULTIPLE)
  instead of eight 512-byte commands, checked at start-up against the old way (the boot log says
  which is used). run.sh uses KVM by itself when this computer allows it (`MOKIE64_ACCEL=tcg` for
  the old software CPU). The Control Panel and Ruth's settings are written half a second after
  the last change (and when the Control Panel closes or the desktop exits), not on every click
  or arrow key, so the Control Panel no longer stalls while it saves.
- **Control Panel:** Up and Down move between Date & Time, Desktop, Mouse, Ruth and About. After a
  click in the time-zone list they pick zones (the list gets a yellow outline); Esc, Tab or a
  click on the page list gives them back to the pages.
- Ruth no longer adds "Say help to hear what I can do" when she does not understand.
- **Drive B: can be written.** FAT32 writing (new and replaced files, folders, rename, move,
  delete, long names with 8.3 short names, both FATs kept equal, FSInfo kept up to date). Console
  COPY/MOVE/REN/DELETE/MD/RD/WRITE/APPEND/TOUCH (with wildcards), Files (Rename, Copy, Delete,
  New Folder), Wordsmith and Bookkeeper Open/Save (type `B:\`). B: has no UNDELETE: deleting
  asks first. run.sh now attaches your own exchange.img and keeps changes
  (`--exchange-template` for the old throwaway test disk). See B-DRIVE-0.27.0.md.
- **Dates on C:.** Files saved from now on keep created and modified dates (in spare bytes, so
  0.26.0 still reads the disk). DIR shows them (/T:C, /O:D), and so does Files' Details.
- Start menu rows are 33 pixels (were 36) so eleven programs fit a 640x480 screen.
- Tests: `sh test-ruth.sh` (Ruth's understanding, her window with screenshots, the voice helper,
  FAT32 writing checked by an independent checker, C: dates). The VM acceptance scripts that
  expected a read-only B: now expect writing.
- Roll back with `bash rollback-to-0.26.0.sh`.

## 0.26.0 addition: For Ruth

- Double-click the MOKI 64 logo in the middle of the desktop: a message box says
  "Dedicated to my friend Ruth who designed this logo but is no longer with us."
- A Console command that HELP does not list.

## 0.26.0 addition: Mouse wheel direction

- The mouse wheel now scrolls the same way everywhere: turn it up and the page moves up.
  Before, the Console was right but the Browser, Files, Wordsmith, Bookkeeper, My Network and
  the Control Panel scrolled the wrong way.
- Control Panel > Mouse has a new "Reverse the scroll wheel" box, kept in SETTINGS.TXT
  (WHEEL=1). Tick it if the wheel still feels backward, for example with a Mac's natural
  scrolling.

## 0.26.0 Matching title bars

- The Files window, the Console and every message box (About MOKI 64, error messages, file
  Details, Rename, Copy, Delete and New Folder) now have the same title bar as the programs:
  the blue gradient, rounded corners, an icon (a folder, a console, an "i"), and drawn
  minimize, maximize and close buttons that light up under the pointer, instead of the old
  `_  []  X` text.
- Message boxes have only a close button.
- The title-bar buttons of these windows act on release, like the programs' (press, then
  let go over the same button).
- Roll back with `bash rollback-to-0.25.0.sh`.

## 0.25.0 Secure pages

- The Browser opens **https://** pages: typed in, from links, and when a page moves to one.
  `FETCH https://...` works in the Console too.
- `run.sh` starts a helper on the computer (scripts/https_helper.py, on 127.0.0.1 only) that
  makes the secure connection with Python's ssl module and checks each site's certificate
  against the computer's trusted certificates. An invalid certificate means the page is not
  opened, and the Browser says why.
- The home page's list now has a secure page to try.
- Tests: over TAP, a trusted and an untrusted test site behind the real helper, through the
  Browser and FETCH.
- Roll back with `bash rollback-to-0.24.0.sh`. See SECURE-PAGES-0.25.0.md.

## 0.24.0 Calculator, and Bookkeeper prints

- New **Calculator** (start menu): Basic and Scientific.
  - Basic: + - x /, %, +/-, 1/x, x^2, square root, memory (MC MR M+ M- MS), C, CE, Back;
    usual precedence, = repeats the last operation, the entry so far shown above the number.
  - Scientific: sin cos tan and asin acos atan (degrees or radians), ln, log, e^x, 10^x, x^y,
    y-th root, n!, brackets, pi, e, EE.
  - Keyboard shortcuts for every key; Ctrl+C copies the result, Ctrl+V pastes a number.
  - Arithmetic on the x87 math unit (19 digits inside, 12 shown), switched on when the
    Calculator first opens; the kernel itself stays free of floating point.
- **Bookkeeper prints**: File > Print... or Ctrl+P prints the current page of the workbook
  with its grid, fonts, colours and fills, over several sheets of paper when it is big.
- The start menu rows are a little shorter so ten entries still fit a 640x480 screen.
- Tests: 835,000 Calculator checks against the C library's math; the Calculator window
  clicked and typed at; a four-page sheet PDF checked with qpdf.
- Roll back with `bash rollback-to-0.23.0.sh` (or `rollback-to-0.22.0.sh`).

## 0.23.0 Printing

- Wordsmith prints: **File > Print...** or **Ctrl+P**.
  - The document goes to the print service (CUPS) on the computer MOKI 64 runs on, as a PDF,
    and CUPS prints it on the computer's default printer (HomePrinter if there is no default).
  - US Letter, 1 inch margins, the same line breaks as on screen; fonts, sizes, bold, italic,
    underline and tab stops are kept (printed as Helvetica, Times or Courier).
  - Sending runs in the background; the status bar shows the result, and a message explains
    what to do if the print service cannot be reached or has no such printer.
- The HTTP client can send a whole request written by the caller (`net::http_send`).
- Tests: a styled two-page PDF checked with qpdf, the IPP messages, and a 2 MiB job sent over
  TAP to a pretend CUPS with every byte checked.
- Roll back with `bash rollback-to-0.22.0.sh`. See PRINT-0.23.0.md.

## 0.22.0 My Network

- New **My Network** window (start menu): finds the printers, routers, computers, phones, TVs
  and other devices on your home network and shows what each one is and offers.
  - Double-click a printer or the router to open its web page in the Browser.
  - Shows names from your router, each device's model or page title, and services such as
    web page, IPP and raw printing, Windows file sharing, SSH, AirPlay and Chromecast.
  - Right-click menu: Open Web Page, Copy Address, Scan Again or Stop Scanning, Copy List.
  - The scan runs in the background; the desktop keeps working.
- New Console command **NETSCAN** (and HELP NETSCAN) does the same scan as a table.
- `run.sh` now tells MOKI which home network the computer is on, so the scan works on Wi-Fi.
  It checks each address through the computer. See MY-NETWORK-0.22.0.md for what that can
  and cannot find.
- The network card has 64 receive and send buffers (was 32), and lwIP has more room for
  connections and addresses, so busy scans do not lose replies.
- Tests: My Network over TAP 12,245 checks against a pretend router, printer and PC; NETSCAN
  in the console tests (42,272 checks in all).
- Roll back with `bash rollback-to-0.21.0.sh`.

## 0.21.0 The Browser goes on the web

- The Browser is now a full window that opens web pages from the network (http://) and HTML
  or text files from drive C:. It replaces the old two-page browser.
- Pages show headings, paragraphs, bold and italic text, links, lists (nested and numbered),
  quotes, simple tables, preformatted text and horizontal lines.
  - Text wraps to the window and re-flows when the window is resized.
  - The page title shows in the title bar.
  - Accented letters, curly quotes and symbols are shown as their nearest plain letters,
    because the fonts have only the 95 standard characters.
  - Pictures appear as their descriptions in [brackets].
  - Scripts and styles are skipped.
- Controls:
  - Back, Forward, Reload/Stop and Home buttons, and an address box (Ctrl+L).
  - The status bar shows the progress, and where a link goes when the pointer is over it.
  - Scroll with the scroll bar, the mouse wheel and the keyboard.
  - Backspace or Alt+Left go back, Alt+Right forward, F5 reloads and Esc stops.
- Pages load without freezing the desktop.
  - The Browser follows redirects and works with servers that keep the connection open.
  - It explains, on a page of its own, when a site cannot be reached, is a secure https://
    site, or is a file rather than a page.
- Right-click menu: Open Link, Copy Link Address, Back, Forward, Reload, Home, Copy Page
  Address and Copy Page Text. Copied text pastes into Wordsmith or Bookkeeper.
- The home page links to sites that still work without https, such as the first web site at
  CERN, FrogFind, 68k.news and Wiby.
- FETCH and the Browser now finish as soon as a page is complete (Content-Length). Before,
  they waited for the server to close the connection.
- Tests:
  - the page engine: 179,000 checks, including 3,000 random pages;
  - the Browser window: home page, files from C:, the address box, scrolling, links, history,
    resizing and the right-click menu;
  - real pages from a Linux web server: relative links, redirects, https redirects, text,
    non-page files, 404, unknown servers, refused connections, and Stop part way.

  All earlier tests pass, and the five kernel builds are clean. Not run in QEMU here.
- See BROWSER-0.21.0.md. Rollback: `sh rollback-to-0.20.0.sh`.

## 0.20.0 Networking

- MOKI 64 can use a network: an Intel e1000 network card driver plus lwIP 2.2.1, a small,
  free TCP/IP network library. lwIP is in third_party/lwip with its licence.
- QEMU now starts MOKI 64 with an e1000 card on its built-in network. MOKI 64 gets the
  address 10.0.2.15 automatically (DHCP) and reaches the internet through your computer.
  `MOKIE64_NET=none` turns the card off.
- New Console commands:
  - **IPCONFIG** shows the card, cable, address, gateway and name servers.
    `IPCONFIG /RENEW` asks for an address again.
  - **PING** host checks a connection (`-N` count, `-T` until Esc).
  - **NSLOOKUP** name looks up a name's address.
  - **FETCH** address [file] gets an http:// web page and shows it or saves it. It follows
    redirects and works with `| MORE`. Secure https:// pages are not supported yet.
  - **PCI** lists the hardware on the PCI bus.
- HELP has a new Network group. Control Panel > About This PC shows the network address.
- Tests: the driver runs against a simulated card, and the whole stack and the real console
  commands run against the Linux network stack over a virtual cable. Together they cover:
  - getting an address by DHCP, pinging both ways, and looking up names;
  - 3 MB downloads byte for byte, including one with 5% of packets lost on purpose;
  - refused connections, Esc, renewing the address, and unplugging the cable.

  `sh test-net.sh` runs them. All earlier tests pass, and the old console renderer test
  works again. The five kernel builds are clean.
- Not yet run in QEMU here: `python3 scripts/net_acceptance.py` does that on your machine.
- See NETWORK-0.20.0.md. Rollback: `sh rollback-to-0.19.2.sh`.

## 0.19.2 Font sizes in Bookkeeper

- Each cell can have its own text size: 8, 10, 11, 12, 14, 18, 24 or 36 pt. The default is
  still 11 pt.
- To change the size, select cells and then do one of these:
  - pick a size from the new size box beside the font box;
  - click the small or big A button;
  - press Ctrl+[ or Ctrl+];
  - use Format > Font Size, Bigger Text or Smaller Text.
- Rows grow to fit the biggest text in them, and text sits along the bottom of the row. Rows
  with text of 12 pt or less stay 22 pixels tall, so existing sheets look exactly the same.
- The 11 fonts were already there, in the first box on the toolbar (and Format > Font...).
- Sizes are saved in the .BKS file, which is now version 3. A workbook that uses only 11 pt is
  still saved as version 2, so 0.17.4 to 0.19.1 can open it. Undo, copy and paste, and Clear
  Formats all handle sizes.
- New tests: 169 core checks and 219 GUI checks. All earlier tests pass; the five kernel builds
  are clean. Not run in QEMU here.
- See BOOKKEEPER-FONTS-0.19.2.md. Rollback: `sh rollback-to-0.19.1.sh`.

## 0.19.1 New names: MOKI 64 and Wordsmith

- The logo now reads **MOKI 64**. It is the same artwork: the E was taken out and a space put
  in its place. The dog, mountains, tagline and banner shape are unchanged. The boot splash,
  the desktop logo and the start-menu icon are made again from it.
- The word processor TUEY 64 is now called **Wordsmith**. The new name is used in the window
  title, desktop icon, taskbar button, start menu, menus, messages and About box. The icon has
  a "W" in place of the "T".
- Elsewhere on screen, MOKIE64 and MOKI64 now read MOKI 64. This covers the About boxes, the
  start menu, the Control Panel, the Console banner, HELP, VER and the browser home page.
  The About boxes show 0.19.1 in place of the old version numbers.
- Unchanged, so existing documents and setups keep working: .TUI files, the C:\DOCS\TUEY folder,
  the MOKIE64_* settings for the launch scripts, the ~/MOKIE64-data folder and serial log tags.
- All host tests pass; the five kernel builds are clean. Not run in QEMU here.
- See RENAME-0.19.1.md. Rollback: `sh rollback-to-0.19.0.sh`.

## 0.19.0 Shared clipboard and right-click menus

- Copy and paste work between TUEY 64 and Bookkeeper:
  - Text from TUEY becomes cells, with tabs as columns and lines as rows. Numbers, $, % and
    formulas are understood.
  - Cells from Bookkeeper become tab-separated text in TUEY.
  - Each program still pastes its own rich copy (styles; formulas) as long as nothing else has
    been copied since.
  - Ctrl+V while typing in a cell pastes the first line.
- Right-click menus:
  - TUEY 64 text: cut, copy, paste, select all, styles, undo.
  - Bookkeeper: cells, headers, charts and page tabs each have their own menu.
  - The desktop: Control Panel, background, Files, About.
  - The Console window: Paste.
- New tests: 77 core and 79 GUI checks. Earlier tests all pass. Not run in QEMU here.
- See CLIPBOARD-0.19.md. Rollback: `sh rollback-to-0.18.0.sh`.

## 0.18.0 Clock, start menu and Control Panel

- The taskbar clock shows local time, with daylight saving and the date. There are 23 time
  zones; the default is US Mountain. You can choose a 12- or 24-hour clock. Clicking the clock
  opens Date & Time.
- A new start menu (the MOKI64 button or Ctrl+Esc) lists every program with an icon: Files,
  TUEY 64, Bookkeeper, Console, Browser and Control Panel, then About and Exit to Console.
- A new Control Panel has four pages:
  - **Date & Time:** time zone, 24-hour clock, date on the taskbar, and a hardware clock kept
    in local time.
  - **Desktop:** eight background colours.
  - **Mouse:** pointer speed and double-click speed, with a box to test double-clicking.
  - **About This PC:** version, processor, memory, screen and disk space.
- Settings are saved in C:\SYSTEM\SETTINGS.TXT.
- New tests: 240,975 clock checks, including 10,016 from the IANA time zone database, and 85
  Control Panel and start menu checks. Earlier tests all pass. Not run in QEMU here.
- See CONTROL-PANEL-0.18.md. Rollback: `sh rollback-to-0.17.4.sh`.

## 0.17.4 Bookkeeper pages

- Bookkeeper workbooks have pages: up to 16, with tabs along the bottom.
  - **+** or F11 adds a page; double-clicking a tab renames it.
  - Ctrl+PgUp and Ctrl+PgDn move between pages.
  - The new Page menu also moves and deletes pages.
- Formulas can use other pages: `=January!B12`, `=SUM('Rent 2026'!B2:B13)`.
  - While typing a formula, clicking another page's tab lets you point at its cells.
  - Renaming a page rewrites the formulas that use it; deleting one turns them into #REF!.
- Each page keeps its own cells, column widths, charts, selection and scroll position.
  - The 16,384 cells are shared across the pages.
  - Charts per workbook go up from 8 to 16.
- `.BKS` files are now version 2. Older files still open, as one page.
- Tests extended (core 254,313 checks, GUI 312). Not run in QEMU here.
- See BOOKKEEPER-PAGES.md. Rollback: `sh rollback-to-0.17.3.sh` (0.17.3 can't open files with pages).

## 0.17.3 Bookkeeper functions

- Bookkeeper has 71 new functions, 90 in all:
  - **Math:** PRODUCT, SUMSQ, SUMPRODUCT, ROUNDUP, ROUNDDOWN, TRUNC, CEILING, FLOOR, EVEN, ODD,
    SIGN, QUOTIENT, FACT, PI.
  - **Statistics:** MEDIAN, MODE, LARGE, SMALL, RANK, STDEV, STDEVP, VAR, VARP, COUNTBLANK.
  - **Conditional:** SUMIF, COUNTIF, AVERAGEIF, SUMIFS, COUNTIFS, AVERAGEIFS, MAXIFS, MINIFS.
    Criteria can be comparisons and can use * and ? wildcards.
  - **Logic and information:** IFERROR, IFNA, CHOOSE, ISBLANK, ISNUMBER, ISTEXT, ISLOGICAL,
    ISERROR, ISNA.
  - **Lookup:** VLOOKUP, HLOOKUP, XLOOKUP, MATCH, INDEX.
  - **Text:** LEFT, RIGHT, MID, TRIM, PROPER, CONCAT, CONCATENATE, FIND, SEARCH, SUBSTITUTE,
    REPLACE, REPT, EXACT, VALUE, TEXT, FIXED, DOLLAR, CHAR, CODE.
  - **Money:** PMT, IPMT, PPMT, FV, PV, NPV.
- **Insert Function** (F3, the fx button, Edit > Insert Function or Help > Functions) lists them
  all by group with what each does, and puts the one you pick into the cell.
- While you type a formula, the status bar shows the syntax of the function you are in.
- Core and GUI tests extended (253,771 and 257 checks). Not run in QEMU here.
- See BOOKKEEPER-FUNCTIONS.md. Rollback: `sh rollback-to-0.17.2.sh`.

## 0.17.2 | MORE

- `COMMAND | MORE` shows any command's output a screen at a time, as in MS-DOS. For example,
  `DIR /S | MORE`, `HELP | MORE` or `TYPE notes.txt | MORE`.
- `MORE FILE` and `MORE < FILE` page a file directly.
- At the `-- MORE --` prompt:
  - Space shows the next screen.
  - Enter shows one more line.
  - Q or Esc stops; the rest of the output is not shown.
- The pager fits the screen it is on: the full-screen console, or the Console window at its
  current size. Long lines count as the rows they wrap onto.
- A `|` inside quotes is ordinary text. Anything other than MORE after a `|` is refused
  with a short message.
- HELP lists MORE, and `HELP MORE` explains the keys.
- New host test: 67 checks on the pipe parsing and on paging real DIR /S, HELP and TYPE output.
  All the earlier tests pass. Not run in QEMU here.
- Rollback: `sh rollback-to-0.17.1.sh`.

## 0.17.1 DIR switches

- DIR takes the MS-DOS switches: /P /W /D /S /B /L /X /C /A /O /T, plus /N and /4.
  - Switches can be joined (/S/W), written straight after DIR (DIR/W), or turned off with a
    minus (/-P).
  - `DIR /?` lists them.
- The plain DIR listing is unchanged apart from three things:
  - Sizes have thousands separators (/-C removes them).
  - B: shows dates.
  - B: hides hidden and system files unless you use /A.
- C: keeps no dates, short names or H/S/R/A attributes, so those switches only take full effect on B:.
- New host test: 130 DIR checks on JoeFS and a FAT32 image. The earlier tests all pass.
  Not run in QEMU here.
- See DIR-SWITCHES-0.17.1.md. Rollback: `sh rollback-to-0.17.0.sh`.

## 0.17.0 Bookkeeper spreadsheet

- New: Bookkeeper, the MOKI64 spreadsheet. Open it from its desktop icon, the taskbar
  button, or by double-clicking a .BKS or .CSV file in Files.
- The sheet has 64 columns by 2,048 rows. You can type and edit cells, select ranges,
  cut, copy, paste, fill down and right, and undo.
- Formulas: 19 functions, references and ranges, and exact decimal arithmetic. Clicking
  cells while typing a formula puts in their references. AutoSum adds up a column or row.
- Formatting: General, Number, Currency, Percent and Thousands with decimals; bold, italic
  and underline; 11 fonts; alignment; text and fill colours; column widths.
- Bar and line charts that you can move and resize, and that follow the data.
- Files: .BKS sheets keep everything. CSV files can be opened and exported, and formulas in
  them are never run.
- TUEY's window frame is now shared with Bookkeeper. TUEY looks the same. F2 now reaches
  desktop windows.
- Host tests:
  - Bookkeeper: 252,322 core checks and 226 GUI checks.
  - TUEY: 4,251,065 core checks, 9,281 GUI checks and 40 Console checks.
  - The kernel builds in all five configurations.
  - Not run in QEMU here.
- See BOOKKEEPER-PHASE1.md. Rollback: `sh rollback-to-0.16.0.sh`.

## 0.16.0 TUEY 64 ruler and tab stops

- A ruler under the toolbar, in inches from the left edge of the text, with eighth-inch
  ticks. View > Ruler shows or hides it.
- Tab stops: left, center and right. Click the ruler to add one; drag one to move it (the
  text follows, and a dotted line shows where it will go); drag it off the ruler to remove
  it; double-click it to change its kind. Stops snap to 1/16 inch. The small box at the
  right end of the ruler (also Format > Left Tab / Center Tab / Right Tab) picks the kind a
  click adds. Format > Clear All Tabs removes them all. Up to 32 stops.
- Past the last stop, the default stops every half inch still apply (grey marks on the ruler).
- Tab stops belong to the whole document in this version; per-paragraph tabs will come with
  paragraph formatting. Every tab change can be undone (Ctrl+Z).
- Saving: documents with tab stops use format 3 (format 2 plus the stops); documents without
  stops are saved exactly as in 0.15.0, so 0.15.0 can still read them.
- Host tests: 4,251,065 core checks, 9,281 GUI checks (361 before a pixel scan for drawing
  outside the window was added), 40 Console checks. Not run in QEMU here.
- Rollback: `sh rollback-to-0.15.0.sh`.

## 0.15.0 TUEY 64 work order: double-click, window frame, desktop icon, more fonts

- Open and Save As dialogs: double-clicking a document does the same as selecting it and
  clicking Open (or Save, which asks before replacing). Folders now open on a double click
  too; one click only selects. Enter still opens whatever is selected.
- Editor: double-click selects a word (or a run of spaces or symbols); triple-click selects
  the paragraph. Typing replaces the selection, as usual.
- TUEY's window has a new frame: rounded corners, a soft shadow, a shaded title bar with the
  TUEY icon and the title in bold DejaVu Sans, and drawn minimize / maximize (restore when
  maximized) / close buttons that light up under the pointer (close turns red). The buttons
  are exactly where they were, so clicks and the QEMU tests are unchanged. Other windows
  keep the old frame.
- Desktop icon: a TUEY 64 icon at the top right of the desktop. One click selects it, a
  double click starts TUEY. Original artwork (scripts/make_tuey_icon.py).
- Fonts: 11 families. New: Liberation Sans, Liberation Serif, Carlito, Caladea, Inter,
  Fira Sans, Crimson Text, Pagella (TeX Gyre). The three font buttons are replaced by a font
  box that opens a list showing each font in itself (Format > Font... too). Licenses in
  assets/fonts/tuey/licenses/.
- Character styles are now 16 bits; the low byte means exactly what it did in 0.14.0, so
  0.14.0 documents open unchanged. Documents that use only DejaVu Sans/Serif/Mono or
  Liberation Sans are still saved in format 1 (readable by 0.14.0); others in format 2.
- Font file: version 2, 16 grey levels per pixel (was 256) to keep the size down: 4.6 MB for
  11 families (was 2.7 MB for 3). Character widths are now measured unhinted, so spacing
  between letters is more even.
- Host tests: 3,861,060 core checks, 310 GUI checks, 40 Console checks. Not run in QEMU here.
- Rollback: `sh rollback-to-0.14.0.sh`.

## 0.14.0 TUEY 64 Phase 2: rich text

- TUEY now has fonts and formatting: DejaVu Sans, Serif and Mono; sizes 8, 10, 11, 12, 14, 18, 24
  and 36 pt; bold, italic and underline, in any mix within a document.
- New toolbar under the menus (font buttons, size list, smaller/bigger, B, I, U) and a new
  Format menu (Alt+O). Shortcuts: Ctrl+B, Ctrl+I, Ctrl+U, Ctrl+] bigger, Ctrl+[ smaller,
  Ctrl+Space plain text. With nothing selected, formatting applies to what you type next.
- Text is laid out proportionally: real character widths, lines as tall as their largest text,
  half-inch tab stops, "Page X of Y" from real line heights (9-inch pages).
- Undo covers formatting changes; copy, cut and paste keep formatting.
- Saving: a document with no formatting is still saved as plain text, byte for byte as before.
  A formatted document is saved as a .TUI file with a small header and its formatting
  (format described in include/tuey.hpp). Phase 1 .TUI and .TXT files open unchanged.
- include/tuey.hpp: one style byte per character, formatting with undo, layout through a
  Metrics object, font reader, file format. kernel/tuey.inc: toolbar, Format menu, drawing.
  Fonts: assets/fonts/tuey-fonts.bin (2.7 MB, from scripts/make_tuey_fonts.py), embedded by
  arch/x86_64/logo.S. The kernel image grows by about 2.7 MB.
- Host tests: 3,098,753 core checks (was 1,299,900), 217 GUI checks (was 121), 40 Console checks.
  Guest test written but not run: scripts/tuey_rich_acceptance.py.
- Rollback: `sh rollback-to-0.13.4.sh`.

## 0.13.4 Faster disk transfers and visible save timing

- include/ata.hpp: each 512-byte sector now moves with one `rep insw` / `rep outsw` instruction
  instead of 256 separate 16-bit port operations. Under QEMU every port operation is a trap, and one
  TUEY save moves about 136 KB (a 64 KB metadata copy written and read back, plus the document), so this
  removes roughly 70,000 traps per save. The commands, flushes and read-back checks are unchanged.
- TUEY's status bar after a save now shows `Saved <name> (disk N ms, list M ms)`; the same numbers go
  to the serial log as `TUEY: save timing ...`. "disk" is writing and verifying; "list" is the Files refresh.
- Rollback: `sh rollback-to-0.13.3.sh`.

## 0.13.3 Optional faster-save setting

- Measured on a RAM disk: one TUEY save makes 17 disk block writes (each sent to the ATA disk as 8
  one-sector commands, about 136 in all), 17 reads and 3 flushes. QEMU's data disk was opened with
  `cache=writethrough`, so every sector waits for the host drive.
- New opt-in: `MOKIE64_CACHE=writeback bash run.sh` opens the data disk with host write caching.
  QEMU still honours MOKI64's flush commands. Default is unchanged (writethrough). The kernel is unchanged.
- Rollback: `sh rollback-to-0.13.2.sh`.

## 0.13.2 Console window runs commands

- The Console window on the desktop used to be an empty black box (that was the C1 stage of the
  project). It now runs the same MOKI64 commands as the full-screen console (HELP, DIR, TYPE, CD,
  CHECKDISK and so on) inside the window, with a prompt, an underline cursor,
  line editing, Up/Down command history, Page Up/Down and mouse-wheel scrollback (400 lines),
  and automatic wrapping when the window is resized. New file: kernel/console_window.inc.
- Commands that ask a question (such as a YES confirmation) show the question in the window and take
  the answer from the keyboard. Typing DESKTOP inside the window just says you are already there.
- Exit to Console and Ctrl+Alt+T still open the full-screen console as before.
- Rollback: `sh rollback-to-0.13.1.sh`.

## 0.13.1 TUEY 64 smoother text

- TUEY text (document, menus, dialogs, status bar) is now drawn anti-aliased from a pre-rendered
  DejaVu Sans Mono table (include/tuey_font.hpp, made by scripts/make_tuey_font.py). Same size and
  layout as before; only the pixel edges changed. The desktop's own title bar text is unchanged.
- run.py: `MOKIE64_SDL_SCALE=0 bash run.sh` picks crisp nearest-neighbour window scaling (default stays smooth).
- Saving is unchanged in this update. Rollback: `bash rollback-to-0.13.0.sh`.

## 0.13.0 TUEY 64 Phase 1 word processor

- Added TUEY 64, a native desktop window for writing plain-text `.TUI` documents:
  File/Edit/View/Help menus, word wrap, scrolling, selection, copy/cut/paste, undo, status bar.
- New, Open, Save and Save As use the existing JoeFS volume; no second file system.
- Taskbar button "TUEY 64"; `.TUI` files open from Moki Navigator.
- Key decoder now also reports Shift. Console, Files and New Folder code is unchanged.
- Host tests: `bash test-tuey.sh`. Guest test (not yet run): `python3 scripts/tuey_acceptance.py`.
- See TUEY-PHASE1-SUMMARY.md and docs/TUEY-PHASE1-TEST-SHEET.md. Rollback: `bash rollback-to-07C-C1.sh`.

## 0.12.9 Cooperative task foundation

- Added an opt-in in-memory kernel task demo. The default kernel is unchanged.
- See WORK-ORDER-07B.md and docs/07B-VALIDATION.md for verification.

## 0.12.8 New Folder dialog

- Show the current parent location and give the empty name field immediate keyboard focus.
- Add a blinking caret, in-place editing, and mouse and Enter acknowledgement.
- Keep the name and show an error when validation or storage fails.
- Refresh and reveal the folder in its parent after successful creation.
- See WORK-ORDER-06A.md for verification.

## 0.12.7 Moki Navigator

- Added a two-pane file manager with a collapsible folder tree, editable
  address, navigation history, status bar and pane-specific scrolling.
- Added New Folder on C: through the existing JoeFS create API.
- Preserved the existing file context menu, C: file operations, B: read-only
  access and the SDL console display repair.
- See WORK-ORDER-06.md for exact source provenance and acceptance evidence.

## 0.12.6 Desktop Branding

- Restored the official logo in full color at 291 × 194 pixels.
- Replaced the bottom-left menu text with Moki's head from the official artwork.
- Switched the QEMU launcher to the SDL 2D display for proportional fullscreen scaling.
- See WORK-ORDER-04.md for verification and screenshots.

# 0.12.5 Resize Pointer

Based on `MOKIE64-0.12.4-Mouse-Pointer(2).zip` (SHA-256 `889b68b04b7d36488e5300f8e979e749348f48ab087575f1490e7905e0de86b0`).

- The desktop and console use a black arrow with a white outline and an upper-left hotspot.
- Visible window borders and corners show horizontal, vertical, or diagonal resize arrows. Hold the left button and drag to resize within the desktop. Maximized windows and modal file dialogs keep their current sizes.
- Existing File Manager icon drawing and file operations are retained.

The production kernel compiled and linked. The cursor test passed under ASan and UBSan, covering resize hit testing, overlapping windows, minimum dimensions, desktop bounds, and cursor pixel restoration at screen edges. ISO generation and interactive boot and dragging remain unverified because xorriso and QEMU are unavailable in the build environment.

# 0.12.3 File Manager

Added folder and file-type icons, right-click menus, Properties, and C: file
operations through JoeFS. See [GUI Work Order 02](FILE-MANAGER-02.md).

# 0.10.2

Console cells grow from 8x16 to 10x20 pixels: exactly +25% on both axes.
1280x800 now provides 128 columns and 40 rows. HELP and shell logic unchanged.
See FONT-ADJUSTMENT.txt for verification and remaining guest checks.

# 0.10.1

Use native 8x16 console text at every supported resolution.
See FONT-SIZE-FIX.txt for verification.

# 0.10.0 Phase 10 candidate

Full-display DOS console, categorized HELP and directories-first C:/B: listings.
See PHASE10-CHANGES.txt and PHASE10-TEST-REPORT.txt.

# 0.9.0 — Phase 9 candidate

DOS-style console, 500-row scrollback, shared safe wildcard batches and verified
C: COPY. See PHASE9-CHANGES.txt and PHASE9-TEST-REPORT.txt.

# 0.8.4

History saves only at SHUTDOWN; recall remains active in memory. See UPDATE-0.8.4.txt.

# 0.8.3

Wildcard C: COPY, silent CD, reduced history work during input and before CLS prompt. See UPDATE-0.8.3.txt.

# Latest reliability correction

See docs/PHASE7-RELIABILITY-CORRECTION.md for current changes, actual checks and unverified VM/latency checks. Prior results below refer to earlier builds.

# Phase 7 correction build — November 16, 2026

- Raised persistent command recall from 16 to 50 entries without changing JoeFS.
  Retains batched saves: eight new commands, five idle seconds, clean SHUTDOWN.
- Up/Down now explicitly repaint the recalled line even if cached console cells
  already match. This is defensive; the original intermittent disappearance was
  not reproduced and its root cause is not established.
- DIR displays non-ASCII filename bytes as [HH]; the font draws a visible box for
  unsupported glyph bytes elsewhere. DIR has no hidden/system filter. DIR /A
  explicitly reports that it is unsupported instead of treating it as a path.
- Normal launch now always selects the packaged populated FAT32 test image.
  Existing exchange.img is preserved, available with --exchange-user. Both images
  remain guest read-only and QEMU uses a disposable snapshot for B:.
- Kept the same folder, scripts, version, slogan, C: system drive and B: exchange.
  No Phase 8 work or legacy Joe OS changes.

The original Phase 7 changelog follows.

# Phase 7 — 0.7.0

- History writes batch after eight new commands or five idle seconds, and flush
  at SHUTDOWN. Failed shutdown saves leave the system running. Existing
  16-command format, ordering and duplicate handling preserved; bulk startup read.
- Measured mean Enter-to-prompt latency: 122.2 → 27.0 ms
  (77.9% reduction), including batched saves, on QEMU/TCG. Raw samples and
  method are in docs/PHASE7-TEST-REPORT.md; host performance will vary.
- Left/Right, Home/End, Backspace/Delete, Insert toggle, Escape, wrapped redraw,
  and Up/Down with unfinished-draft restoration. DIR uses tab stops.
- MOKIE64 0.7.0 boot header, VER and ABOUT, with official slogan:
  “No Windows. No Gates. No Problems.”
- Populated read-only FAT32 fixture with TEST.TXT and a long filename; normal
  first launch copies it, run-fat32.sh selects it on existing installations.
- Automated keyboard, reboot/history, exact-byte import, storage/recovery,
  malformed FAT32, launcher and failed-save checks. No filesystem format change.
- Limits: abrupt power loss can lose the unsaved history batch; FAT32 remains
  read-only; no desktop or graphical apps added.

# Phase 6 — 0.6.0

- FAT32 read-only exchange drive B:, root/nested traversal, 8.3 and validated ASCII VFAT names.
- Fragmented/binary/empty imports staged, flushed and byte-verified before JoeFS commit.
- Bounds, chain-cycle, BPB/FSInfo, partition and mirrored-FAT checks.
- Separate never-overwritten exchange image; disposable QEMU snapshot protection.
- A: alias for C:, DRIVE command, DEL alias; REN and DELETE /P retained.
- Last 16 commands persist across reboot; Up/Down recall.
- FAT32 writes explicitly deferred.

# 0.5.0 — Phase 5

- FREE now reconciles unique live, protected, metadata, fallback-held and available
  blocks, plus exact logical file bytes and counts. Shared snapshot extents are
  counted only once.
- CHECKDISK reports both superblocks, the first precise error per metadata copy,
  affected entry/recovery ID and related block, selected generation and totals.
  It also runs when no filesystem can mount. It remains strictly read-only.
- Validation now rejects malformed recovery path components, path/name mismatch,
  inconsistent recovery timestamps and impossible retention intervals.
- Added 16 corruption fixtures and 120 interrupted/torn overwrite cases, exact
  allocation-accounting tests, genuine Phase 4 implementation fixtures and guest
  whole-image read-only checks.
- Existing Phase 4 disk format, recovery slots, file commands and launcher remain
  compatible. No journal or destructive repair mode added.

# 0.4.0 — Phase 4

- Added durable protected DELETE, UNDELETE listings/restores and retention settings.
- Stored eight recovery records and protected extents inside checksummed snapshots.
- Added UTC RTC dates, ten-day retention, conservative invalid/backwards-clock handling.
- Added ambiguous-name selection and safe alternate restore destinations.
- Added confirmed DELETE /P, zero-write verification and explicit interruption limits.
- Added confirmed RENAME replacement; retained Phase 3 file/directory commands.
- Added guarded v1-to-v2 metadata conversion and automatic pre-launch backup rollback.
- Added recovery, migration, interruption, full-disk and cold-boot guest acceptance tests.
- Kept JoeOS64 layout, run/build/setup commands and persistent data location.

Phase 3 source and documentation are preserved under backups/ and docs/history/phase3/.
- 0.32.0: Realtek RTL8168 wired driver (include/rtl8168.hpp), see RTL8168-0.32.0.md. Unverified on hardware.
- 0.32.2: RTL8168 receive-gate fix for newer chips; NICINFO command.
- 0.32.3: RTL8168 init order (rings before enable), PCIDAC, MaxTxPacketSize 0x27 for newer chips; NICINFO shows ring registers.
- 0.32.4: turn on bus mastering in the PCI bridges above the network card; NICINFO shows bridge/device command registers.
- 0.33.0: PRINTER ADDRESS command: asks a network printer (IPP) what formats it accepts.
- 0.33.1: printing straight to a saved network printer (PRINTER saves its address) as 300 dpi PWG raster; PDF/CUPS path kept when no printer is saved.
- 0.34.0: WIFI command (read-only look at the Wi-Fi chip).
