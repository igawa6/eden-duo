<p align="center">
  <img src="src/android/app/src/main/res/drawable/ic_yuzu.png" width="128" alt="Eden Duo">
</p>

<h1 align="center">Eden Duo</h1>

<p align="center">
  A Nintendo Switch emulator for Android with live companion screens: on the second display of a dual-screen handheld, or next to the game on a single screen.
</p>

<div align="center">
  <a href="https://discord.gg/r6vBWKAqCK"><img src="https://img.shields.io/badge/Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord"></a>&nbsp;<a href="https://ko-fi.com/igawa6"><img src="https://img.shields.io/badge/Support_me_on_Ko--fi-F16061?style=for-the-badge&logo=ko-fi&logoColor=white" alt="Ko-fi"></a>&nbsp;<a href="https://ko-fi.com/polls/7th-Poll-Next-Switch-Game-on-Eden-Duo-N2D42APT91"><img src="https://img.shields.io/badge/%F0%9F%97%B3%EF%B8%8F_Next_Game_Poll-1ABC9C?style=for-the-badge" alt="Poll"></a>
</div>

---

Eden Duo is a fork of the [Eden](https://git.eden-emu.dev/eden-emu/eden) Switch emulator for Android. On a device with two screens, such as the AYN Thor, the game runs on the top screen as usual and the bottom screen shows a touch **companion** for the game you are playing. On a phone, tablet or foldable, the game and the companion share one screen. A companion shows maps, party and inventory menus, status, and more, all driven by the running game's live state.

Companions are separate, installable **`.dsmod.zip` packages**, one per game, so a companion can be updated without updating the emulator. This repository holds the emulator source code and the Eden Duo APK. Companion packages, their documentation and screenshots live in **[Eden Duo Companions](https://github.com/igawa6/eden-duo-companions)**.

## Supported Games

| No | Game | Title ID | Patch Version | Contributor/<br>Supporter |
|---:|------|----------|---------------|:---------:|
| 1 | [Persona 5 Royal](https://github.com/igawa6/eden-duo-companions#persona-5-royal) | `01005CA01580E000` | 1.0.2 | 🥇<br><a href="https://www.reddit.com/user/gymgooner123"><img src="https://img.shields.io/badge/gymgooner123-FF4500?style=flat-square&logo=reddit&logoColor=white" style="vertical-align: middle;" alt="gymgooner123"></a> |
| 2 | [Metroid Dread](https://github.com/igawa6/eden-duo-companions#metroid-dread) | `010093801237C000` | 2.1.0 | |
| 3 | [The Legend of Zelda: Link's Awakening](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-links-awakening) | `01006BB00C6F0000` | 1.0.1 | |
| 4 | [Mario Kart 8 Deluxe](https://github.com/igawa6/eden-duo-companions#mario-kart-8-deluxe) (also with CTGP-DX v1.1.1) | `0100152000022000` | 4.0.1, 4.0.0, 3.0.3 | |
| 5 | [Super Mario Bros. Wonder](https://github.com/igawa6/eden-duo-companions#super-mario-bros-wonder) | `010015100B514000` | 1.2.1 | ⭐<br><a href="https://www.patreon.com/cw/KalebPowell"><img src="https://img.shields.io/badge/KalebPowell-FF424D?style=flat-square&logo=patreon&logoColor=white" style="vertical-align: middle;" alt="KalebPowell"></a> |
| 6 | [Animal Crossing: New Horizons](https://github.com/igawa6/eden-duo-companions#animal-crossing-new-horizons) | `01006F8002326000` | 3.0.3 | 🥇<br><a href="https://ko-fi.com/W5J3253HW9"><img src="https://img.shields.io/badge/MsMeriBerry-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="MsMeriBerry"></a> |
| 7 | [Fire Emblem: Three Houses](https://github.com/igawa6/eden-duo-companions#fire-emblem-three-houses) | `010055D009F78000` | 1.2.0 | |
| 8 | [The Binding of Isaac: Afterbirth+ and Repentance DLC](https://github.com/igawa6/eden-duo-companions#the-binding-of-isaac-afterbirth-and-repentance-dlc) | `010021C000B6A000` | 1.7.9b | 🥇<br><a href="https://ko-fi.com/U3I527XBIL"><img src="https://img.shields.io/badge/Armando_Chacon-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Armando Chacon"></a> |
| 9 | [Pokémon Brilliant Diamond / Luminescent Platinum](https://github.com/igawa6/eden-duo-companions#pokemon-brilliant-diamond-luminescent-platinum) | `0100000011D90000` | 1.3.0 (vanilla or Luminescent Platinum 2.2F) | 🗳️<br><a href="https://ko-fi.com/polls/Next-Switch-Game-on-Eden-Duo-M0V127VUYA"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 10 | [Pokémon Shining Pearl / Luminescent Platinum](https://github.com/igawa6/eden-duo-companions#pokemon-shining-pearl-luminescent-platinum) | `010018E011D92000` | 1.3.0 (vanilla or Luminescent Platinum 2.2F) | 🗳️<br><a href="https://ko-fi.com/polls/Next-Switch-Game-on-Eden-Duo-M0V127VUYA"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 11 | [Crash Team Racing Nitro-Fueled](https://github.com/igawa6/eden-duo-companions#crash-team-racing-nitro-fueled) | `0100F9F00C696000` | 1.0.15 | |
| 12 | [Dragon Quest III HD-2D Remake](https://github.com/igawa6/eden-duo-companions#dragon-quest-iii-hd-2d-remake) | `01003E601E324000` | 1.1.0, 1.1.2 | 🥇<br><a href="https://ko-fi.com/G0I027XSOG"><img src="https://img.shields.io/badge/jzc-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="jzc"></a> |
| 13 | [Chained Echoes](https://github.com/igawa6/eden-duo-companions#chained-echoes) | `0100C510166F0000` | 1.41 | 🥇<br><a href="https://ko-fi.com/U7U31RLL6S"><img src="https://img.shields.io/badge/Jadesigns-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Jadesigns"></a> |
| 14 | [Yoru Tomosu](https://github.com/igawa6/eden-duo-companions#yoru-tomosu) | `0100C2901153C000` | 1.0.0 | 🥇<br><a href="https://ko-fi.com/igawa6/commissions"><img src="https://img.shields.io/badge/Anon.-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Anon."></a> |
| 15 | [Diablo III: Eternal Collection](https://github.com/igawa6/eden-duo-companions#diablo-iii-eternal-collection) | `01001B300B9BE000` | 2.7.7, 2.7.6 | 🥇<br><a href="https://ko-fi.com/Z2B723BQK6"><img src="https://img.shields.io/badge/shy-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="shy"></a> |
| 16 | [Farming Simulator: Nintendo Switch Edition](https://github.com/igawa6/eden-duo-companions#farming-simulator-nintendo-switch-edition) | `0100D04004176000` | 1.5.0.1 | 🥇<br><a href="https://ko-fi.com/igawa6/commissions"><img src="https://img.shields.io/badge/Anon.-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Anon."></a> |
| 17 | [VA-11 Hall-A: Cyberpunk Bartender Action](https://github.com/igawa6/eden-duo-companions#va-11-hall-a-cyberpunk-bartender-action) | `010086500D3C8000` | 1.0.0 | ⭐<br><a href="https://ko-fi.com/matinc"><img src="https://img.shields.io/badge/Mati-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Mati"></a> |
| 18 | [The Legend of Zelda: Breath of the Wild](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-breath-of-the-wild) | `01007EF00011E000` | 1.9.0, 1.6.0 | 🗳️<br><a href="https://ko-fi.com/polls/2nd-Poll-Next-Switch-Game-on-Eden-Duo-Q6B3284653"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 19 | [Castlevania: Belmont's Curse](https://github.com/igawa6/eden-duo-companions#castlevania-belmonts-curse) | `0100BA4026E94000` | 1.1.0 | 🥇<br><a href="https://www.reddit.com/user/gymgooner123"><img src="https://img.shields.io/badge/gymgooner123-FF4500?style=flat-square&logo=reddit&logoColor=white" style="vertical-align: middle;" alt="gymgooner123"></a> |
| 20 | [Super Mario Odyssey](https://github.com/igawa6/eden-duo-companions#super-mario-odyssey) | `0100000000010000` | 1.4.1 | 🥈<br><a href="https://ko-fi.com/s/9e92af191b"><img src="https://img.shields.io/badge/Chip_In-C0C0C0?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Chip In"></a> |
| 21 | [The Legend of Zelda: Echoes of Wisdom](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-echoes-of-wisdom) | `01008CF01BAAC000` | 1.1.0 | 🗳️<br><a href="https://ko-fi.com/polls/3rd-Poll-Next-Switch-Game-on-Eden-Duo-C7J128KB48"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 22 | [Dave the Diver](https://github.com/igawa6/eden-duo-companions#dave-the-diver) | `010097F018538000` | 1.0.6.1267 | ⭐<br><a href="https://discord.gg/r6vBWKAqCK"><img src="https://img.shields.io/badge/jadesigns.-5865F2?style=flat-square&logo=discord&logoColor=white" style="vertical-align: middle;" alt="jadesigns."></a> |
| 23 | [Persona 3 Portable](https://github.com/igawa6/eden-duo-companions#persona-3-portable) | `0100DCD01525A000` | 1.0.0 (base game) | ⭐<br><a href="https://github.com/jschroeder1"><img src="https://img.shields.io/badge/jschroeder1-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="jschroeder1"></a><br><a href="https://github.com/speerit1"><img src="https://img.shields.io/badge/speerit1-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="speerit1"></a> |
| 24 | [Fire Emblem Engage](https://github.com/igawa6/eden-duo-companions#fire-emblem-engage) | `0100A6301214E000` | 2.0.0 | 🥇<br><a href="https://ko-fi.com/igawa6/commissions"><img src="https://img.shields.io/badge/Anon.-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Anon."></a> |
| 25 | [Octopath Traveler 0](https://github.com/igawa6/eden-duo-companions#octopath-traveler-0) | `01005270232F2000` | 1.0.5 | 🥇<br><a href="https://ko-fi.com/W7W1DAK7T"><img src="https://img.shields.io/badge/TwoBitSprite-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="TwoBitSprite"></a> |
| 26 | [Pokémon Sword](https://github.com/igawa6/eden-duo-companions#pokemon-sword) | `0100ABF008968000` | 1.3.2 | 🥇<br><a href="https://ko-fi.com/Y1Q8291E0L"><img src="https://img.shields.io/badge/Khaz_Otter-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Khaz Otter"></a> |
| 27 | [Pokémon Shield](https://github.com/igawa6/eden-duo-companions#pokemon-shield) | `01008DB008C2C000` | 1.3.2 | 🥇<br><a href="https://ko-fi.com/Y1Q8291E0L"><img src="https://img.shields.io/badge/Khaz_Otter-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Khaz Otter"></a> |
| 28 | [Cult of the Lamb](https://github.com/igawa6/eden-duo-companions#cult-of-the-lamb) | `01002E7016C46000` | 1.5.27, 1.5.28 | ⭐<br><a href="https://github.com/AlterDigga"><img src="https://img.shields.io/badge/AlterDigga-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="AlterDigga"></a> |
| 29 | [Kirby's Return to Dream Land Deluxe](https://github.com/igawa6/eden-duo-companions#kirbys-return-to-dream-land-deluxe) | `01006B601380E000` | 1.0.0 | ⭐<br><a href="https://ko-fi.com/fabvx"><img src="https://img.shields.io/badge/fabvx-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Support fabvx on Ko-fi"></a> |
| 30 | [Monster Sanctuary](https://github.com/igawa6/eden-duo-companions#monster-sanctuary) | `0100A0F00DA68000` | 2.1.0.32 | 🥇<br><a href="https://ko-fi.com/igawa6/commissions"><img src="https://img.shields.io/badge/Anon.-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Anon."></a> |
| 31 | [My Time at Sandrock](https://github.com/igawa6/eden-duo-companions#my-time-at-sandrock) | `0100B63016916000` | 1.4.2 | 🥇<br><a href="https://ko-fi.com/U7U71VTM7K"><img src="https://img.shields.io/badge/Helen_Tracy-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Helen Tracy"></a> |
| 32 | [Resident Evil 4](https://github.com/igawa6/eden-duo-companions#resident-evil-4) | `010099A00BC1E000` | 1.0.2 | 🗳️<br><a href="https://ko-fi.com/polls/4rd-Poll-Next-Switch-Game-on-Eden-Duo-I7Z428XZNI"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 33 | [The Legend of Zelda: Skyward Sword HD](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-skyward-sword-hd) | `01002DA013484000` | 1.0.1 | 🥇<br><a href="https://discord.gg/r6vBWKAqCK"><img src="https://img.shields.io/badge/eminham-5865F2?style=flat-square&logo=discord&logoColor=white" style="vertical-align: middle;" alt="eminham"></a> |
| 34 | [Star Ocean: The Second Story R](https://github.com/igawa6/eden-duo-companions#star-ocean-the-second-story-r) | `010065301A2E0000` | 1.1.0 | ⭐<br><a href="https://discord.gg/r6vBWKAqCK"><img src="https://img.shields.io/badge/jadesigns.-5865F2?style=flat-square&logo=discord&logoColor=white" style="vertical-align: middle;" alt="jadesigns."></a> |
| 35 | [Pokémon Legends: Z-A](https://github.com/igawa6/eden-duo-companions#pokemon-legends-za) | `0100F43008C44000` | 2.0.2 | ⭐<br><a href="https://ko-fi.com/sickops"><img src="https://img.shields.io/badge/Sickops-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Support Sickops on Ko-fi"></a> |
| 36 | [FINAL FANTASY RESONANCE](https://github.com/igawa6/eden-duo-companions#final-fantasy-resonance) | `0100606026F12000` | 1.0.1 | ⭐<br><a href="https://github.com/danielcamilo1"><img src="https://img.shields.io/badge/danielcamilo1-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="danielcamilo1"></a><br><a href="https://github.com/victorcarre6"><img src="https://img.shields.io/badge/victorcarre6-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="victorcarre6"></a> |
| 37 | [The Legend of Zelda: Tears of the Kingdom](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-tears-of-the-kingdom) | `0100F2C0115B6000` | 1.4.3 | ⭐<br><a href="https://github.com/aldotms89"><img src="https://img.shields.io/badge/aldotms89-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="aldotms89"></a> |
| 38 | [Digimon Story Time Stranger](https://github.com/igawa6/eden-duo-companions#digimon-story-time-stranger) | `010062E01FE0C000` | 1.2.2 | ⭐<br><a href="https://github.com/TorchicIsla"><img src="https://img.shields.io/badge/TorchicIsla-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="TorchicIsla"></a> |
| 39 | [Pokémon Legends: Arceus](https://github.com/igawa6/eden-duo-companions#pokemon-legends-arceus) | `01001F5010DFA000` | 1.1.1 | 🗳️<br><a href="https://ko-fi.com/polls/5th-Poll-Next-Switch-Game-on-Eden-Duo-Y2S729BJ48"><img src="https://img.shields.io/badge/Poll_Winner-1ABC9C?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Poll Winner"></a> |
| 40 | [Xenoblade Chronicles X: Definitive Edition](https://github.com/igawa6/eden-duo-companions#xenoblade-chronicles-x-definitive-edition) | `0100453019AA8000` | 1.0.2 | 🥇<br><a href="https://ko-fi.com/Q5X32A9KIV"><img src="https://img.shields.io/badge/Pokemonlover-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Pokemonlover"></a> |
| 41 | [Pokémon Mystery Dungeon: Rescue Team DX](https://github.com/igawa6/eden-duo-companions#pokemon-mystery-dungeon-rescue-team-dx) | `01003D200BAA2000` | 1.0.0 to 1.0.2 | ⭐<br><a href="https://github.com/TorchicIsla"><img src="https://img.shields.io/badge/TorchicIsla-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="TorchicIsla"></a> |
| 42 | [Mario & Luigi: Brothership](https://github.com/igawa6/eden-duo-companions#mario--luigi-brothership) | `01006D0017F7A000` | 1.0.1 | ⭐<br><a href="https://ko-fi.com/fabvx"><img src="https://img.shields.io/badge/fabvx-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Support fabvx on Ko-fi"></a> |
| 43 | [Metroid Prime Remastered](https://github.com/igawa6/eden-duo-companions#metroid-prime-remastered) | `010012101468C000` | 1.0.0 | ⭐<br><a href="https://github.com/dhjohn0"><img src="https://img.shields.io/badge/dhjohn0-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="dhjohn0"></a> |
| 44 | [The Legend of Zelda: Tears of the Kingdom Purah Pad](https://github.com/igawa6/eden-duo-companions#the-legend-of-zelda-tears-of-the-kingdom-purah-pad) | `0100F2C0115B6000` | 1.0.0 – 1.2.0 | ⭐<br><a href="https://ko-fi.com/sickops"><img src="https://img.shields.io/badge/Sickops-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Support Sickops on Ko-fi"></a> |
| 45 | [Xenoblade Chronicles 3](https://github.com/igawa6/eden-duo-companions#xenoblade-chronicles-3) | `010074F013262000` | 2.2.0 | ⭐<br><a href="https://github.com/arlomonroe"><img src="https://img.shields.io/badge/arlomonroe-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="arlomonroe"></a> |
| 46 | [FINAL FANTASY VI (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-vi-pixel-remaster) | `0100AA001415E000` | update v458752 | ⭐<br><a href="https://github.com/blocker-3"><img src="https://img.shields.io/badge/blocker--3-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="blocker-3"></a> |
| 47 | [Hades II](https://github.com/igawa6/eden-duo-companions#hades-ii) | `0100A00019DE0000` | Base, v655360 | ⭐<br><a href="https://ko-fi.com/sickops"><img src="https://img.shields.io/badge/Sickops-F16061?style=flat-square&logo=ko-fi&logoColor=white" style="vertical-align: middle;" alt="Support Sickops on Ko-fi"></a> |
| 48 | [FANTASY LIFE i: The Girl Who Steals Time](https://github.com/igawa6/eden-duo-companions#fantasy-life-i-the-girl-who-steals-time) | `0100755017EE0000` | 2.2.0 | ⭐<br><a href="https://github.com/blocker-3"><img src="https://img.shields.io/badge/blocker--3-181717?style=flat-square&logo=github&logoColor=white" style="vertical-align: middle;" alt="blocker-3"></a> |
| 49 | [Kirby and the Forgotten Land](https://github.com/igawa6/eden-duo-companions#kirby-and-the-forgotten-land) | `01004D300C5AE000` | 1.1.0 | ⭐<br><a href="https://github.com/AlterDigga"><img src="https://img.shields.io/badge/AlterDigga-181717?style=flat-square&logo=github&logoColor=white" alt="AlterDigga"></a> |
| 50 | [DRAGON BALL Sparking! ZERO](https://github.com/igawa6/eden-duo-companions#dragon-ball-sparking-zero) | `010035F022078000` | 2.0.76 | ⭐<br><a href="https://github.com/bitesnake3"><img src="https://img.shields.io/badge/bitesnake3-181717?style=flat-square&logo=github&logoColor=white" alt="bitesnake3"></a> |
| 51 | [FINAL FANTASY I (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-i-v-pixel-remaster) | `01000EA014150000` | update v262144 | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 52 | [FINAL FANTASY II (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-i-v-pixel-remaster) | `01006B7014156000` | update v196608 | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 53 | [FINAL FANTASY III (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-i-v-pixel-remaster) | `01002E2014158000` | update v196608 | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 54 | [FINAL FANTASY IV (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-i-v-pixel-remaster) | `01004B301415A000` | update v262144 | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 55 | [FINAL FANTASY V (Pixel Remaster)](https://github.com/igawa6/eden-duo-companions#final-fantasy-i-v-pixel-remaster) | `0100AA201415C000` | update v327680 | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 56 | [Sonic Racing CrossWorlds](https://github.com/igawa6/eden-duo-companions#sonic-racing-crossworlds) | `01006E001823C000` | 2.00 | ⭐<br><a href="https://github.com/aaron4567891-prog"><img src="https://img.shields.io/badge/aaron4567891--prog-181717?style=flat-square&logo=github&logoColor=white" alt="aaron4567891-prog"></a> |
| 57 | [Dragon Quest Builders](https://github.com/igawa6/eden-duo-companions#dragon-quest-builders) | `010008900705C000` | 1.0.0, 1.0.1 | ⭐<br><a href="https://github.com/mrsnicoleahall"><img src="https://img.shields.io/badge/mrsnicoleahall-181717?style=flat-square&logo=github&logoColor=white" alt="mrsnicoleahall"></a> |
| 58 | [Dragon Quest Builders 2](https://github.com/igawa6/eden-duo-companions#dragon-quest-builders-2) | `010042000A986000` | 1.7.3 | ⭐<br><a href="https://github.com/mrsnicoleahall"><img src="https://img.shields.io/badge/mrsnicoleahall-181717?style=flat-square&logo=github&logoColor=white" alt="mrsnicoleahall"></a> |
| 59 | [Disney Dreamlight Valley](https://github.com/igawa6/eden-duo-companions#disney-dreamlight-valley) | `0100D39012C1A000` | 1.25.3 | ⭐<br><a href="https://github.com/mrsnicoleahall"><img src="https://img.shields.io/badge/mrsnicoleahall-181717?style=flat-square&logo=github&logoColor=white" alt="mrsnicoleahall"></a> |
| 60 | [Sea of Stars](https://github.com/igawa6/eden-duo-companions#sea-of-stars) | `01008C0016544000` | 3.0.60151a | ⭐<br><a href="https://github.com/SeverusQT"><img src="https://img.shields.io/badge/SeverusQT-181717?style=flat-square&logo=github&logoColor=white" alt="SeverusQT"></a> |
| 61 | [The Witcher 3: Wild Hunt](https://github.com/igawa6/eden-duo-companions#the-witcher-3-wild-hunt) | `0100E67012924000` | 4.04b | ⭐<br><a href="https://github.com/mrsnicoleahall"><img src="https://img.shields.io/badge/mrsnicoleahall-181717?style=flat-square&logo=github&logoColor=white" alt="mrsnicoleahall"></a> |
| 62 | [DRAGON QUEST XI S: Echoes of an Elusive Age - Definitive Edition](https://github.com/igawa6/eden-duo-companions#dragon-quest-xi-s-echoes-of-an-elusive-age-definitive-edition) | `01006C300E9F0000` | 1.0.3 | ⭐<br><a href="https://github.com/mrsnicoleahall"><img src="https://img.shields.io/badge/mrsnicoleahall-181717?style=flat-square&logo=github&logoColor=white" alt="mrsnicoleahall"></a><br><a href="https://github.com/GeigeeTech"><img src="https://img.shields.io/badge/GeigeeTech-181717?style=flat-square&logo=github&logoColor=white" alt="GeigeeTech"></a> |
| 63 | [Donkey Kong Country: Tropical Freeze](https://github.com/igawa6/eden-duo-companions#donkey-kong-country-tropical-freeze) | `0100C1F0051B6000` | 1.0.2 (v131072) | ⭐<br><a href="https://github.com/Sauce4117"><img src="https://img.shields.io/badge/Sauce4117-181717?style=flat-square&logo=github&logoColor=white" alt="Sauce4117"></a> |
| 64 | [Persona 4 Golden](https://github.com/igawa6/eden-duo-companions#persona-4-golden) | `010062B01525C000` | 1.0.2 | ⭐<br><a href="https://github.com/revvv991"><img src="https://img.shields.io/badge/revvv991-181717?style=flat-square&logo=github&logoColor=white" alt="revvv991"></a> |
| 65 | [FINAL FANTASY X/X-2 HD Remaster](https://github.com/igawa6/eden-duo-companions#final-fantasy-x-x-2-hd-remaster) | `0100BC300CB48000` | 1.0.0 (English) | ⭐<br><a href="https://github.com/Borealising"><img src="https://img.shields.io/badge/Borealising-181717?style=flat-square&logo=github&logoColor=white" alt="Borealising"></a> |
| 66 | [OCTOPATH TRAVELER](https://github.com/igawa6/eden-duo-companions#octopath-traveler) | `010057D006492000` | 1.0.5 (v327680) | ⭐<br><a href="https://github.com/GeigeeTech"><img src="https://img.shields.io/badge/GeigeeTech-181717?style=flat-square&logo=github&logoColor=white" alt="GeigeeTech"></a> |
| 67 | [Hades](https://github.com/igawa6/eden-duo-companions#hades) | `0100535012974000` | Base, v589824 | ⭐<br><a href="https://github.com/nathacks"><img src="https://img.shields.io/badge/nathacks-181717?style=flat-square&logo=github&logoColor=white" alt="nathacks"></a> |
| 68 | [Rhythm Heaven Groove](https://github.com/igawa6/eden-duo-companions#rhythm-heaven-groove) | `0100D9F01D474000` | Base (no update) | ⭐<br><a href="https://github.com/yizerah"><img src="https://img.shields.io/badge/yizerah-181717?style=flat-square&logo=github&logoColor=white" alt="yizerah"></a> |
| 69 | [Unicorn Overlord](https://github.com/igawa6/eden-duo-companions#unicorn-overlord) | `010069401ADB8000` | 1.05 (v262144) | ⭐<br><a href="https://github.com/AwsomeFox"><img src="https://img.shields.io/badge/AwsomeFox-181717?style=flat-square&logo=github&logoColor=white" alt="AwsomeFox"></a> |

⭐ Companion contributor. Big thanks for your mods creation!

🥇 Commissioned companion. Huge thanks for your support!

🗳️ Poll winner. Thanks to everyone who voted!

🥈 Chip-in companion. Thanks to everyone who chipped in!  
<br>

Compatibility is intentionally strict. Each companion is written for exact game builds and checks the running build before it loads. On any other version it does not load and shows a notice, instead of reading memory it does not understand.

Details, screenshots and downloads for each companion: **[Eden Duo Companions](https://github.com/igawa6/eden-duo-companions)**.

## Features

- **Second-screen companion.** The game on the main screen, and a touch companion page on the second display.
- **One screen works too.** Simulated mode draws the game and the companion together on a single display, with a layout editor to place and size both, and a portrait layout with touch controls for phones.
- **Live game state.** Companions read the running game's memory every frame. There are no save-file snapshots and no polling delays.
- **Installable packages.** Add a companion from the game's *Add-ons* menu with its `.dsmod.zip`. Packages are validated (title, build, file layout and module checksums) before they are installed.
- **Native companion modules.** A package can carry a small native module for games whose data is too complex for a declarative manifest. Modules talk to the emulator through a small, versioned C interface and never ship inside the APK.
- **Touch that feels native.** Taps, press-and-hold gestures, drag and drop, animated page and layout changes, and haptic feedback on the second screen.
- **Second screen your way.** Swap the screens, stretch the companion, or open another app on the second screen for games without a companion.
- **Built for handhelds.** Change-driven partial redraws, tile-based texture uploads and an optional GPU compositor keep the second screen at full frame rate without costing the game frames.

## What's New

See the [changelog](CHANGELOG.md).

## Requirements

- Android 13 or newer, arm64 (`arm64-v8a`).
- Any Android phone, tablet, foldable or handheld. A second display is optional: without one, the companion is shown next to the game (developed and tested on the AYN Thor).
- Your own legally obtained game dump, the matching update, and your console's keys and firmware.
- The exact game version listed in [Supported Games](#supported-games).

## Install

1. Download the latest `EdenDuo-*.apk` from [Releases](https://github.com/igawa6/eden-duo/releases) and install it.
2. Set up the emulator as usual: keys, firmware, and your games folder.
3. Download a companion package from [Eden Duo Companions](https://github.com/igawa6/eden-duo-companions).
4. In Eden Duo, long-press the game, open **Add-ons** and tap **Install**. In the **Content type** dialog choose **Dual screen mods**, tap **OK**, then select the `.dsmod.zip` file. The companion appears in the Add-ons list as `<Name>-<version>`, for example `MetroidDreadDS-1.0.0`.
5. Launch the game. The companion appears on the second screen, or next to the game on a single screen, once the game reaches gameplay.

![Installing a companion: Add-ons, Install, Dual screen mods](dist/screenshots/addons_dualscreen.png)

Eden Duo uses its own app ID (`dev.igawa6.edenduo`), so it installs alongside other Eden builds and keeps separate data.

## Launching from a Frontend

| Frontend | Setup |
|----------|-------|
| [CocoonFE](https://github.com/inssekt/CocoonFE) | Built in, thanks to [cream-neapolitan](https://github.com/cream-neapolitan). In Cocoon, open **Settings → Library & Data → Refetch Platforms**. Then, for each game you want on Eden Duo, open the game's settings and set **Player Override** to **Eden Duo**. |
| [ES-DE](https://es-de.org) (Android) | Copy [`es-de/es_systems.xml`](dist/frontends/es-de/es_systems.xml) and [`es-de/es_find_rules.xml`](dist/frontends/es-de/es_find_rules.xml) into `ES-DE/custom_systems/` and restart ES-DE. **Eden Duo (Standalone)** becomes the default Switch emulator. |

The ES-DE files are the upstream files from [es-de-android-custom-systems](https://github.com/GlazedBelmont/es-de-android-custom-systems), with only the Eden Duo entries added.

### Control the Companion from a Frontend

A frontend that keeps its own screen on the second display can start a game with the companion hidden and show or hide it later.

- **Start hidden:** launch the game with the string extra `companion` set to `hidden`. The companion stays down until it is shown.
- **Show, hide and status:** `call()` on `content://<package>.control` with the method `show`, `hide` or `status`. Each answers a Bundle with the booleans `companion_available` (a companion is loaded and a second screen exists) and `companion_shown` (it is on screen now).
- **Follow changes:** register a `ContentObserver` on `content://<package>.control/status`. It is notified when the companion is shown or hidden (by the frontend, the toggle gesture, the Quick Settings tile or the in-game menu), when a game starts or ends, and when a companion finishes loading. Ask `status` again on each notification.
- **Permission:** callers need `<package>.permission.CONTROL_COMPANION`, which is `dangerous`. A frontend with Shizuku or root can grant it with `pm grant <frontend package> <package>.permission.CONTROL_COMPANION`.

`<package>` is Eden Duo's app ID (`dev.igawa6.edenduo` for the release build).

## Dual Screen

Dual-screen options are in **Settings → Graphics → Dual screen**. Each game can also have its own values: long-press the game, open **Settings → Graphics → Dual screen**. A game's own value overrides the global one. Long-press a setting there to reset it to the global value.

| Setting | Options | What it does |
|---------|---------|--------------|
| **Mode** | Automatic (default) / Physical / Simulated / Off | Physical shows the companion on a real second screen. Simulated draws it on the same screen as the game. Automatic uses Physical when a second screen is detected, otherwise Simulated. Off loads no companion for the game and applies on the next launch. |
| **Layout** | Automatic (default) / Stacked / Side by side / Custom | For Simulated mode. Automatic fits as much of the game and the companion as possible. Stacked and Side by side use a fixed split. Custom is what you placed in the layout editor. |
| **Swap Screens** | On / Off | Switch which display runs the game and which shows the companion. Choose the layout that suits your dual-screen handheld, including Retroid or AYANEO Android devices with an extra display. Works from the game list and from frontends. |
| **Companion Ratio** | Fit (default) / Stretch | Fit keeps the companion's shape and adds bars if needed. Stretch fills the screen. |
| **No Companion** | Icon (default) / Black / Off / App | What the second screen does for a game without a companion. Icon shows the game icon dimmed on black. Black leaves it black. Off opens no window, so the second screen is free for other apps. App launches your chosen guide app, browser, media player or another installed app on the second/bottom screen when the game starts; pick it in the **App** row below, with search. Until you choose one, App works like Off. |

- No Companion can be changed while a game runs. It applies when you return to the game (Icon and Black from the next start).
- With Swap Screens on and a game that has no companion, Off (or App with no app chosen) keeps the game on the main screen.

### Play on One Screen (Simulated Mode)

On a device without a second display, Eden Duo shows the companion next to the game by itself. On a dual-screen device you can choose it too.

1. Open **Settings → Graphics → Dual screen** and set **Mode** to **Simulated**, or leave it on **Automatic**.
2. Start a game that has a companion. Held sideways, the game and the companion sit side by side. Held upright without a controller, the screen splits into game, companion and touch controls.
3. To place them yourself, open the in-game menu and choose **Edit dual screen layout**. Drag the game or the companion to move it, drag a corner to resize it, then press **Done**. The layout is saved for that game.

If a second display disconnects while you play, the game pauses and asks whether to continue on one screen.

### Set Swap Screens for a Game

Put gameplay on the display you prefer and keep the companion within easy reach on the other. This is especially useful when a Retroid or AYANEO Android handheld's extra display gives you a different layout from a built-in dual-screen device.

1. In the game list, **long-press the game** and open **Settings**.
2. Open **Graphics → Dual screen**.
3. Set **Swap Screens** to **On** to put the game on the second display and the companion on the main display. Set it to **Off** to keep the game on the main display.
4. Start the game from Eden Duo or your frontend. It uses that game's saved screen layout.

This choice is **per game**. To use one layout as the default, change **Settings → Graphics → Dual screen → Swap Screens** from Eden Duo's main settings. Long-press the per-game setting to restore the global default.

### Open Another App on the Bottom Screen for a Game

A game without a companion can still make good use of both screens. Keep a walkthrough in a guide app or browser, play media, or open another installed app on the second/bottom screen alongside the game.

1. In the game list, **long-press the game** and open **Settings**.
2. Open **Graphics → Dual screen**.
3. Set **No Companion** to **App**.
4. Open the **App** row and search for the installed guide app, browser, media player or other app you want to launch.
5. Start the game. Eden Duo launches the chosen app on the second/bottom display for games without a companion. In a browser, open the guide you want to use.

The app choice is **per game**: choose a guide app for one game and a media player for another. You can also set a default from Eden Duo's main **Settings → Graphics → Dual screen** settings. Long-press a per-game setting to inherit the global choice.

For a quiet screen, choose **Icon** or **Black**; choose **Off** to leave it available for apps you open yourself. Icon/Black changes during play take full effect on the next game start.

## Contribute to Another Game

Eden Duo is not limited to the games above. Anyone can write a companion for another game and ship it as a `.dsmod.zip`, without changing or rebuilding the emulator. Runtime 19 gives you pages declared in JSON, plus an optional native module for game data that JSON cannot reach. AI assistance is welcome: let an assistant do the repetitive reverse engineering, then check every value against the game's own screens.

Start here: [Contribute to Another Game](https://github.com/igawa6/eden-duo-companions/blob/main/docs/CONTRIBUTE.md)

Game-specific module sources, tests and build targets live in [eden-duo-companions/native](https://github.com/igawa6/eden-duo-companions/tree/main/native). This repository provides the generic runtime and shared ABI/SDK.

## Build

Requirements: JDK 17, Android SDK 36, NDK 28.2.13676358, CMake 3.31.6.

```sh
cd src/android
export ANDROID_HOME=$HOME/Android/Sdk
export ANDROID_NDK_ROOT=$ANDROID_HOME/ndk/28.2.13676358

# Local test build ("Eden Duo Dev", installs beside the release build)
./gradlew assembleMainlineRelWithDebInfo

# Release build, signed with your own key
export ANDROID_KEYSTORE_FILE=/path/to/release.jks
export ANDROID_KEYSTORE_PASS=...
export ANDROID_KEY_ALIAS=...
./gradlew assembleMainlineRelease
```

The APK is written to `src/android/app/build/outputs/apk/mainline/<buildType>/`.

A desktop build (`eden-cli`) is supported for companion development. It can run a companion headlessly and capture both screens.

## How It Works

The dual-screen runtime lives in `src/core/mods/`. Each tick it:

1. Samples the game: memory points, pointer chains, and the companion's native module.
2. Evaluates derived values and handles touch input.
3. Redraws only what changed on the companion page.
4. Hands the page to the second display.

The package format, the module interface and the method used to build a companion for a new game are documented in the [Eden Duo Companions docs](https://github.com/igawa6/eden-duo-companions/tree/main/docs).

## Repository Layout

Eden Duo is upstream Eden plus a small, game-agnostic layer. Nothing in this repository knows about a particular game: no title IDs, memory offsets, asset formats or game names live in the runtime. Everything specific to a game is a companion package, loaded at run time from the companions repository.

| Path | Contents |
|------|----------|
| `src/core/mods/` | The dual-screen runtime: manifest parser, sampling, derived values, page renderer, touch and controller input, the native-module host. Generic by design — every feature is driven by manifest keys and published values. |
| `src/video_core/dsmod/` | The second-screen compositor and the aux-display routing in the renderer. |
| `src/android/app/src/duo/`, `app/duo.gradle` | The Android branding and the Eden Duo app layer (library badges, companion fetch, second display). |
| `src/yuzu_cmd/dsmod_harness.*` | The desktop test harness built into `eden-cli`: a virtual or windowed second screen (`--aux-virtual`, `--aux-window`), headless screenshots and scripted input, so a companion can be developed and tested on a PC before it reaches a device. |
| `src/tests/core/mods/` | Unit and golden tests for the runtime. |
| `tools/duo/`, `.upstream/` | How this fork tracks Eden nightly: the sync script, the ledger of upstream files Duo touches, and the list of deliberate divergences. |

Reverse-engineering notes, per-game research, capture tooling and the maintainer's own workflow are not part of this repository; only the runtime, its tests and the tools needed to build and keep it in sync with upstream are published.

## Game Assets

Eden Duo and its companions ship **no game assets**. Companion art and text are decoded at runtime from the player's own game files. Game data, keys, firmware and ROMs must not be uploaded to this repository or its releases.

## AI Assistance

Eden Duo was developed with AI assistance. The dual-screen runtime, the companion modules and the reverse engineering of each game were written with an AI coding assistant, then reviewed, tested and verified on real hardware.

If anything is wrong with Eden Duo, report issues here rather than to upstream Eden.

## Kind Words from Eden Dev

![Kind Words from Eden Dev](dist/screenshots/kind_words.png)

## Credits and License

Eden Duo is based on the open-source [Eden](https://git.eden-emu.dev/eden-emu/eden) emulator and its predecessors.

Eden Duo is an independent fork. It is not affiliated with or endorsed by the Eden project or Nintendo. All trademarks belong to their respective owners.

Eden Duo is free software, released under the [GNU General Public License v3.0](LICENSE.txt).
