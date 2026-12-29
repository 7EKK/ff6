# The downloads

The [Releases page](https://github.com/jeff-strutb/ff6/releases) has the finished game for the Mac, Windows, Linux, Android, the iPhone
and iPad. None of them holds data of the game: on its first launch it asks for the player's own copies, checks each by MD5, makes its data
of them and plays. Later launches go straight to the game, and an update makes the data anew by itself if it has to.

| The player's copy | | MD5 |
|---|---|---|
| Final Fantasy III (USA) (Rev 1), `.sfc` | needed | `544311e104805e926083acf29ec664da` |
| Final Fantasy VI (Japan), `.sfc` | needed | `97bf78e916b80f47cf35edf502be34dc` |
| Final Fantasy VI Advance (USA) and (Japan), `.gba` | both together add the bonus content | `d1c3d1798a3f347fbab41f151c99dece`, `09daf6531ded19b7921367084e439b2f` |
| Final Fantasy Anthology - Final Fantasy VI (USA) (Rev 1), `.bin` | adds the two movies | `5f5b379fb4e313923b89f8863c9d08a2` |

After the setup none of these is needed any more. Those that add something can be added later with Add Files in the pause screen.

## Where the saves and the data are

| The game on | keeps them in |
|---|---|
| Windows, Linux | `saves` and `data`, beside the program |
| macOS | the same two in `Final Fantasy VI Data`, beside the app; not in it, for that would break its signature |
| Android, iPhone, iPad | the app's own storage; the data is left out of backups, the saves are in them |

**Deleting the game's folder, or the app on a phone, deletes both.**

Saves of earlier versions, which were in the system's folders, are copied over on the first start and also left where they were. A new version
that is unpacked somewhere else copies the saves and the data of the copy played last; the system's folder keeps a note of where that is, and
nothing else. Where the game's folder cannot be written (an app opened straight from Downloads, a locked folder) the system's folder
is used until it can be, and then all is copied over.

To update on Windows and Linux, unpack the new version over the old folder, or start the new one once before deleting the old one.

## How it works

`native/ff6/setup` is the first launch, inside the game's own program: `setup.c` checks the files and makes the data, `places.c` finds the folders
and brings saves over, `convert/` turns the cartridges' data into the game's, and `setup_<system>` has the screens (AppKit, Win32, GTK 3, UIKit;
Android's are in `release/android/java`). The program is never changed or built on the player's machine, and it starts no other program.
[setup.h](../native/ff6/setup/setup.h) explains the rest.

## Building them

On a Mac, from commits and never from the files being worked on:

```bash
release/build.sh
```

`release/build.sh windows linux` builds only those. The downloads are put in `build/release/dist`. What it needs is said at its top.

| | |
|---|---|
| `build.sh` | builds, packages, signs and looks through all of it |
| `data.sh` | the MD5 of what the setup has to make, without the bonus content and with it. It compares the C converter with [convert.py](../native/ff6/tools/convert.py), and stops where they differ |
| `check_payload.py` | fails the build if a download holds data of the cartridges or the disc |
| `check_starts.py` | fails the build if a download has a script in it, or a program that can start another one |
| `test_setup.py` | tries a finished download without a window: first start, old saves, an update in place, a copy in a new folder, a locked folder, a setup that was cut off |
| `android_key.sh` | once: makes the key that signs every Android release |
| `publish.sh` | publishes `dist` on the Releases page. It refuses what is not signed, not notarized or not built from the commit being released |

The Mac's app is signed with the Developer ID certificate and notarized with `NOTARIZE=1` through the account Xcode is signed in to. The
Windows program and the `.ipa` are not signed; players sign the `.ipa` themselves.
