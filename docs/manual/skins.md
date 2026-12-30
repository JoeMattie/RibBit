# Change the colours with skins

A skin changes the colours of the whole app. RibBit has five ready-made skins, and you can make your own, save it as a file, and share it with other people. To change only the colour of one instrument's number and notes, see [Choose the colour of an instrument](sounds.md#choose-the-colour-of-an-instrument).

## Choose a skin

1. Click **Options** in the lower control row.
2. Click **Settings**, then **Skins**.
3. Click one of the five skins: **RibBit**, **Lavender**, **Candy**, **Gunmetal**, or **Daylight** for a bright room.

A click changes the whole app at once, also while a song plays. Pictures of songs and the covers of MP3 files get these colours too. The choice belongs to this computer and is still there after a restart. On a light skin, the word "Bit" in the logo is dark.

## Show instrument colours in the notes

Below the skin cards in **Settings** > **Skins** is the switch **Instrument colour in the notes**. It is off at first, and the same choice counts for every skin.

Turn it on to move the hue of each note a quarter of the way to the hue of its instrument. The brightness stays, low notes stay dark and high ones bright, and a grey instrument changes nothing. The border of a note still shows its instrument. The small pictures in the **Pattern Grid**, the pictures of songs and the covers of MP3 files follow the switch. It is remembered with the app's settings, is not part of the song, and **Undo** does not change it. In your own skin, the preview shows the notes in the colour of the current instrument while the switch is on.

## Make a skin of your own

1. Choose the skin that your own skin should begin from.
2. Click **Make your own...**. RibBit copies the chosen skin and opens its page. The name has a number after it, such as Daylight 2, and "(not saved)" until you save it.
3. Click one of the eight colour buttons to pick another colour: **Background**, **Panels**, **Buttons**, **Words**, **On and chosen**, **Record, Clear**, **Automation**, or **Automation page**. **Automation** is the colour of automation notes and of the edges on controls that a note changes. **Automation page** is the background on which these notes lie. As long as you do not pick it, it goes along with **Panels**. **Reset to default** in the picker takes back the colour that you picked there. It is then as in the first skin again, and **Automation page** goes along with **Panels** again. Escape during a drag brings back the colour from before the drag.
4. Move the sliders for the notes and the instruments:
   - **Hues** has **First hue** and **Last hue**, from the hue of each C to that of the B two octaves higher.
   - **Brightness** has the brightness of the lowest and of the highest notes.
   - **Saturation** goes from grey notes to the full colours.
   - **Strength** sets how saturated the colours are that instruments have at first.
5. Double-click a slider to return it to what the first skin has. **Back to Daylight** takes back all the changes from the first skin; it then becomes **Take that back**, to bring them back.
6. Click **Save** in the title row. RibBit saves your skin as a `.skin` file in the folder Skins. A press on **Save** again asks **Really replace?** before it changes the file. If you do not want a change, choose **Back to Daylight** or make another skin.

In your own skin, the filled boxes of the **Mixer** follow the colours that you pick. The empty cells of the **Note Grid** and the **Pattern Grid** follow **Buttons** and **Panels**, not **Words**: the darker shade is mixed from **Panels** and **Buttons**, and the brighter shade sits between it and **Buttons**. Your skin looks as before until you pick **Automation** or **Automation page**. If somebody else changes or deletes the file of your own skin, **Save** makes a new file and tells you its name. Nothing of the other file is lost.

## Rename, delete, or share a skin

Open the page of your own skin with **Change this skin...** below the cards.

- **Rename** gives your skin and its file another name.
- **Delete** asks **Really delete?** first. A press that counts deletes the skin for good, and also deletes its file. RibBit then uses the skin that yours was made from.
- **Save** keeps the skin as a file in the folder Skins, which you can give to others.
- **Show in folder** shows the file of your skin.

To add a skin that somebody gave you, drop its file on the window of RibBit. To share a skin, give the other person its `.skin` file, or copy it into their folder Skins.

## Where skins are kept

Your skins are files that end in `.skin`. They are separate from your songs in `Songs` and your own sounds in `Sounds`.

- On a Mac, they are in `RibBit/Skins` inside **Documents**.
- On Windows, your own skins are in **Documents**, in `RibBit\Skins`, so every new version of RibBit finds them. RibBit also reads a folder Skins beside `RibBit.exe`. That is useful on a USB stick: copy your skin files into a folder `Skins` beside the app, and you have them on every computer.

![The Settings panel from 0.1.0-test.70 open on Skins, in the light skin Daylight 2. The top row shows Settings, Sound, MIDI, Folders and Skins, with Skins chosen in blue and Close at the right. Six cards stand in a row: RibBit, Lavender, Candy, Gunmetal, Daylight and Daylight 2, which is chosen with a tick; then Make your own.... Below the cards are the switch Instrument colour in the notes, off, Change this skin..., the line "Pictures of songs and the covers of MP3 files get these colours too.", and Show in folder. The window behind is in Daylight 2 and the word Bit in the logo is dark. The Pattern Grid chips show the colours of notes and instruments, and track 15 has metal arp notes with interval marks. The panel covers the lower control row, including Options and Tempo, the instrument row, the rest of the left shelf, and the piano; the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and the E-5 note at track 13, step 1 is selected.](../images/settings-skins.png)

![The Skin panel from 0.1.0-test.70 for the saved own skin Daylight 2, in its light colours. Its title row shows the button ‹ Skins, the name Daylight 2, Save in grey, Rename, Delete, Back to Daylight and Close. Under APP are the eight colour buttons Background, Panels, Buttons, Words, On and chosen, Record and Clear, Automation, and Automation page. Under NOTES are Hues 134° to 104°, Brightness 30 to 71, and Saturation 77%. Under INSTRUMENTS is Strength 100%. ALL NOTES, FROM LOW TO HIGH shows three rows of note colours. The line below says "Click a colour to pick another one. Reset to default in the picker, or a double click on a slider, brings back what Daylight has." The panel covers the lower control row, including Options and Tempo, the instrument row, the rest of the left shelf, and the piano; the first row of the left shelf stays visible. Pattern 03 in the bottom row of column 5 is chosen and its chip is clear glass, and the E-5 note at track 13, step 1 is selected.](../images/skin-page.png)

## Limits

Nobody has tried the skins or **Instrument colour in the notes** by hand on Windows or with a touch screen. A real MIDI keyboard has nothing to do with skins. If you have a problem, please tell us.

See [Screen and controls](controls.md#settings-help-and-about) for the rest of **Settings**, and [Version notes](version-notes.md) for what changed in test 65.

[Back to the RibBit manual](../manual.md)
