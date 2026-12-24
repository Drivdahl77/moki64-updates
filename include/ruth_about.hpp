#pragma once
// Ruth (MOKI 64 0.28.11): what she says when you ask her to explain MOKI 64.
// Plain text only, in short paragraphs so she can speak them one after another.
// Each paragraph must stay under 340 characters (her window and speech buffer limits).
#include <stdint.h>

namespace ruth{
enum AboutTopic:uint8_t{
 AB_OVERVIEW,AB_MAKER,AB_PROGRAMS,AB_WORDSMITH,AB_BOOKKEEPER,AB_NAVIGATOR,AB_CONSOLE,AB_BROWSER,
 AB_NETWORK,AB_CALCULATOR,AB_RUTH,AB_FILES,AB_NETWORKING,AB_INSIDE,AB_MULTITASK,AB_RUNNING,
 AB_KEYS,AB_NAME,AB_PRINTING,AB_EVERYTHING,AB_TOPIC_COUNT
};

struct AboutPart{uint8_t topic;const char* text;};

// In reading order. "Tell me everything" reads every paragraph; a single topic reads its own.
static const AboutPart about_parts[]={
 {AB_OVERVIEW,"MOKI 64 is a 64-bit multitasking operating system written by Joe Drivdahl. It is a complete system built from scratch, not a copy of Windows, Linux or anything else, and it starts from the bare computer with its own code."},
 {AB_OVERVIEW,"It has a graphical desktop with windows, a taskbar and a start menu, and you can run several programs at once, each in its own window. It works with a mouse and keyboard, and with your voice through me."},
 {AB_OVERVIEW,"It comes with its own programs: Wordsmith for writing, Bookkeeper for spreadsheets, Navigator for files, a Console, a Browser, My Network, a Calculator, a Control Panel, and me, Ruth, your assistant."},
 {AB_OVERVIEW,"You can ask me about any one of them, for example explain Wordsmith, or say tell me everything about MOKI 64 and I will go through the whole system."},

 {AB_MAKER,"MOKI 64 was designed and directed by Joe Drivdahl, who is the author and owner of the project. Copyright 2026 Joe Drivdahl, all rights reserved."},
 {AB_MAKER,"It began as a project called Joe OS 64 and grew into MOKI 64. The code was written together with AI programming assistants under Joe's direction. Parts of the networking come from the open source lwIP library, which is credited in the project notices."},
 {AB_MAKER,"The MOKI 64 logo was designed by a friend of Joe's named Ruth, and I am named in her honor."},

 {AB_PROGRAMS,"The programs are: Wordsmith, the word processor. Bookkeeper, the spreadsheet. Navigator, the file manager. Console, a command line like old DOS. Browser, for web pages. My Network, which shows the computers and printers around you. Calculator. Control Panel for settings. And me, Ruth."},
 {AB_PROGRAMS,"Open any of them from the start menu, by clicking its icon, or just ask me, for example open Wordsmith."},

 {AB_WORDSMITH,"Wordsmith is the word processor. It has eleven fonts, bold, italic and underline, a ruler with tab stops, find and replace, undo and redo, copy and paste, and printing."},
 {AB_WORDSMITH,"You can also dictate to it. Say take a letter, then speak, and I type what you say, with punctuation spoken as words. I can also find, replace, delete and format text when you tell me to."},
 {AB_WORDSMITH,"Wordsmith was called TUEY 64 in early versions."},

 {AB_BOOKKEEPER,"Bookkeeper is the spreadsheet. It has around ninety functions, formulas, several pages in tabs, charts, eleven fonts from eight to thirty-six points, sorting, inserting and deleting rows and columns, find and replace, undo and redo."},
 {AB_BOOKKEEPER,"It saves its own format, and it can read and write CSV files so you can share data with other programs. I can work in it by voice: sort, total, find, replace, and change cells. It was called Bubba 64 in early versions."},

 {AB_NAVIGATOR,"Navigator is the file manager. It shows your drives and folders, and lets you open, copy, move, rename, delete and create files and folders, with the mouse or the keyboard."},
 {AB_NAVIGATOR,"It also knows your documents, so I can find them for you by date or by words, such as show me the documents I wrote last Tuesday."},

 {AB_CONSOLE,"The Console is a command line in the style of MS-DOS. It has commands such as DIR, TYPE, COPY, MORE, PATH, IPCONFIG, PING, NSLOOKUP, FETCH, PCI, NETSCAN and SHUTDOWN. You can run it in a window, or full screen, and type DESKTOP to return to the desktop."},

 {AB_BROWSER,"The Browser shows web pages. It has its own page engine for headings, text, links and lists. For secure https sites it gets help from the host computer. It is simple on purpose, and not meant to replace a full modern browser."},

 {AB_NETWORK,"My Network scans the local network and shows the computers, printers and other devices it finds, with their addresses, so you can see who is connected."},

 {AB_CALCULATOR,"The Calculator has a basic mode and a scientific mode. You can also ask me for sums, percentages, tips, unit conversions and dates, by voice or by typing."},

 {AB_RUTH,"I am Ruth, the assistant built into MOKI 64. You can talk to me by pressing Control and Space and typing, or by saying my name when the voice helper is running. I can open programs, take letters, find your documents, do sums, set reminders, make notes, search the web, and edit documents and spreadsheets for you."},
 {AB_RUTH,"I can also ask ChatGPT when you tell me to, and I keep an answer only if you say remember that. You can teach me your own questions, answers and actions in my lexicon file. Say help to hear more of what I can do."},

 {AB_FILES,"There are two drives. Drive C is the main drive, using MOKI 64's own file system called JoeFS 64. It keeps copies of important blocks, so it can recover after a bad shutdown."},
 {AB_FILES,"Drive B is an exchange drive in the common FAT32 format. You can read and write it, so it is the way to move files between MOKI 64 and other computers. I can back up your documents to drive B when you ask."},

 {AB_NETWORKING,"MOKI 64 has its own network driver for Intel network cards, and a TCP and IP network stack. That gives it web access, ping, name lookup and the network scan. It can print through the CUPS print service on the host computer."},

 {AB_INSIDE,"Inside, MOKI 64 is written in C plus plus and assembly language, with no operating system underneath. It is started by the Limine boot loader on UEFI computers, draws the screen straight into the display memory, and talks directly to the keyboard, mouse, disks and network card."},
 {AB_INSIDE,"The voice features run in a small helper program on the host computer, which does speech recognition and speech output and reaches ChatGPT. The secret key for ChatGPT stays on the host computer and is never stored inside MOKI 64."},

 {AB_MULTITASK,"MOKI 64 is multitasking: you can have Wordsmith, Bookkeeper, the Browser and others open together and switch between them. Long jobs are split into small steps that take turns, so the desktop stays responsive while they work."},

 {AB_RUNNING,"MOKI 64 runs on a 64-bit PC with UEFI, or in the QEMU virtual machine, which is how it is tested. To build it you need a Linux computer with Python, a C plus plus compiler, xorriso and QEMU. Then run build dot S H and run dot S H."},
 {AB_RUNNING,"I should be honest that most testing so far has been in QEMU, so real hardware may behave differently."},

 {AB_KEYS,"Some handy keys. Control and Escape opens the start menu. Control and Space talks to me. Control Alt F switches full screen on and off. Control Alt T opens the Console. Control P prints. Control Z undoes and Control Y redoes."},

 {AB_KEYS,"No mouse? Hold Alt and press the arrow keys to move the pointer. Add Shift to move fast, or Control to move slowly. Alt and Enter clicks, Alt and Delete right clicks, and Alt and Insert holds the button down so you can drag a window, then again to let go."},

 {AB_NAME,"MOKI 64 is the name of the system, and 64 is for 64-bit. Its slogan is No Windows. No Gates. No Problems. The earlier project name was Joe OS 64."},

 {AB_PRINTING,"MOKI 64 prints by handing the document to the CUPS print service on the host computer, so any printer set up there works. Press Control P in Wordsmith or Bookkeeper, or tell me to print it."},
};
static const unsigned about_part_count=sizeof about_parts/sizeof about_parts[0];

inline unsigned about_count(uint8_t topic){
 unsigned n=0;for(unsigned i=0;i<about_part_count;++i)if(topic==AB_EVERYTHING||about_parts[i].topic==topic)++n;return n;
}
// The k-th paragraph of a topic (or of everything), or nullptr past the end.
inline const char* about_get(uint8_t topic,unsigned k){
 for(unsigned i=0;i<about_part_count;++i)if(topic==AB_EVERYTHING||about_parts[i].topic==topic){if(k==0)return about_parts[i].text;--k;}
 return nullptr;
}
}
