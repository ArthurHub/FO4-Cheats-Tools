# Translating Cheats and Tools

One file translates the panel, its quick launch entry and its page in Mods Config. Each game has its own name for it:
`CheatsToolsFO4VR_<language>.txt` in Fallout 4 VR, `CheatsToolsFO4_<language>.txt` in flat Fallout 4. The two files are
the same, apart from their names.

## Make the File

1. Copy `CheatsToolsFO4VR_en.txt` (`CheatsToolsFO4_en.txt` in flat Fallout 4), which the mod installs in
   `Data\Interface\Translations`, to `CheatsToolsFO4VR_<language>.txt`. `<language>` is your game's code for the
   language, as in its own `Fallout4_<language>.txt` there (`de`, `fr`, `ru`).
2. Change the text after each tab, and keep the key before it.
3. Keep `{}`, `{0}` and `{1}`: the panel puts values there. A `.one` key is the text for one, `.other` for any other
   number. A `.flat` key is the text in flat Fallout 4 where it differs.
4. The `config.` keys are the mod's page in Mods Config. The `f4cf.` keys at the end are words the panel's controls
   share with other mods, as the keyboard's.
5. Save it as UTF-8.

Names from the game's data, as items, NPCs, perks and map markers, come from the game in its own language: the file
does not translate them.

## Install and Test It

- Put it in `Data\Interface\Translations`, beside the English file. With a mod manager, make a mod of its own that has
  only `Interface\Translations\CheatsToolsFO4VR_<language>.txt`. For flat Fallout 4, name a copy
  `CheatsToolsFO4_<language>.txt`.
- The texts are in the language of Mods Config's menu: the game's, or the one picked under **Language** on the front
  page of **Mods Config FO4 VR** (**Mods Config FO4** in flat Fallout 4). A text your file lacks shows in English.
- To see an edit, pick another language there, Save, then pick yours again and Save: the file is read again, with no
  restart.
- The log says how many texts your file lacks: `Documents\My Games\Fallout4VR\F4SE\CheatsToolsFO4VR.log`, or
  `Fallout4\F4SE\CheatsToolsFO4.log` in flat Fallout 4. Set **Log level** to **Debug**, in the **Developer** section of
  the mod's page in Mods Config, to have it list them.

## Share It

You may publish your translation as a mod of its own, with only the files. Contributions are welcome too: send it on
[GitHub](https://github.com/ArthurHub/FO4-Cheats-Tools/issues) or Nexus, and it ships with the mod.
