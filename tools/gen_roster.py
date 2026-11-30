#!/usr/bin/env python3
"""Writes roster.txt (editable, read by the game at start) and src/roster_default.c (same text built in)."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = """# ANIME CROSSOVER ARENA - roster
# One fighter per line, fields separated by |
# id|SHORT NAME|Full name|Series|Style|Special|Ultimate|Awakening|HP|Speed|weapon|special type|colour 1|colour 2|voice set|flags
# weapon: sword fist dagger spear gun   special type: rush orb ice wave counter
# voice set 0-5: built-in placeholder voice (replaced by fighters/<id>/voice/*.wav if present)
# flags: N = no cursed energy (pierces guard, 2 substitutions)  R = 7:3 ratio crits  O = overtime awakening at 30 s
# Models: fighters/<id>/model.obj + texture.tga (see MODELS.txt). Without files a neutral test model is used.
"""
R = [
 # Demon Slayer
 ("tanjiro","TANJIRO","Tanjiro Kamado","Demon Slayer","Sword / all-rounder","Water Wheel","Hinokami Kagura","Demon Slayer Mark",1000,7.4,"sword","rush","2e8b57","e0412f",0,""),
 ("nezuko","NEZUKO","Nezuko Kamado","Demon Slayer","Kicks / close range","Exploding Blood","Blood Flame Spiral","Demon Form",980,7.6,"fist","rush","f28bb3","ff5a3c",2,""),
 ("zenitsu","ZENITSU","Zenitsu Agatsuma","Demon Slayer","Counter / very fast","Thunderclap and Flash","Flaming Thunder God","Sleep Mode",900,8.4,"sword","rush","ffd400","fff3a0",3,""),
 ("rengoku","RENGOKU","Kyojuro Rengoku","Demon Slayer","Power / long reach","Rising Scorching Sun","Ninth Form: Rengoku","Hashira Focus",1100,7.0,"sword","wave","ff7a1a","ffd23f",0,""),
 # Jujutsu Kaisen
 ("itadori","ITADORI","Yuji Itadori","Jujutsu Kaisen","Close-range combos","Divergent Fist","Black Flash Chain","Vessel Mode",1000,7.6,"fist","rush","e04a4a","2a2a3b",5,""),
 ("gojo","GOJO","Satoru Gojo","Jujutsu Kaisen","Zone control","Lapse: Blue","Hollow Purple","Domain Expansion",950,7.2,"fist","orb","7fb9ff","f2f2f2",1,""),
 ("megumi","MEGUMI","Megumi Fushiguro","Jujutsu Kaisen","Summoner","Divine Dogs","Max Elephant","Chimera Shadow Garden",980,7.2,"fist","wave","303a6b","1b1b24",2,""),
 ("sukuna","SUKUNA","Ryomen Sukuna","Jujutsu Kaisen","Aggressive / traps","Dismantle","Fire Arrow","Domain Expansion",1000,7.4,"fist","wave","c2185b","ffb0c8",1,""),
 ("toji","TOJI","Toji Fushiguro","Jujutsu Kaisen","Rushdown / weapons","Inverted Spear of Heaven","Playful Cloud Chain","Heavenly Restriction",1050,8.0,"spear","rush","3b3f45","1b1b1f",5,"N"),
 ("nanami","NANAMI","Kento Nanami","Jujutsu Kaisen","Counter / precision","Ratio Technique 7:3","Collapse","Overtime",1050,7.0,"sword","counter","d9c27a","e8d9a8",4,"RO"),
 # My Hero Academia
 ("deku","DEKU","Izuku Midoriya","My Hero Academia","All-rounder / mobile","Delaware Smash","Smash Chain","One For All 100%",1000,7.6,"fist","rush","1f7a4d","1b3b2a",2,""),
 ("bakugo","BAKUGO","Katsuki Bakugo","My Hero Academia","Aerial / explosive","AP Shot","Howitzer Impact","Glowing Blasts",1000,7.6,"fist","orb","ff8c1a","f2e3b0",5,""),
 ("todoroki","TODOROKI","Shoto Todoroki","My Hero Academia","Control / ice and fire","Ice Wall","Flashfreeze Heatwave","Both Sides Unleashed",1000,7.0,"fist","ice","4fd2ff","e84a4a",2,""),
 ("allmight","ALL MIGHT","All Might","My Hero Academia","Power","Detroit Smash","United States of Smash","Muscle Form",1150,7.0,"fist","rush","1d4ed8","ffd400",0,""),
 # Blue Exorcist
 ("rin","RIN","Rin Okumura","Blue Exorcist","Sword / flames","Blue Flame Slash","Kurikara Inferno","Satan's Flames Unleashed",1000,7.6,"sword","wave","2f6bff","1c1c28",3,""),
 ("yukio","YUKIO","Yukio Okumura","Blue Exorcist","Ranged / pistols","Double Shot","Exorcism Barrage","Awakened Demon Eye",950,7.2,"gun","ice","1e2a44","2b2b30",2,""),
 ("shura","SHURA","Shura Kirigakure","Blue Exorcist","Sword / counter","Snake Fang","Seven Serpent Seal","Battle Frenzy",980,7.6,"sword","counter","c0392b","b3202a",4,""),
 ("mephisto","MEPHISTO","Mephisto Pheles","Blue Exorcist","Trickster / teleports","Time Stop Trap","Space-Time Spell","Demon King Form",980,7.2,"dagger","orb","f2f2f2","5b3a8a",1,""),
 # Seven Deadly Sins
 ("meliodas","MELIODAS","Meliodas","Seven Deadly Sins","Counter","Full Counter","Revenge Counter","Demon Mode",1000,7.4,"sword","counter","ffd400","e3c45a",4,""),
 ("ban","BAN","Ban","Seven Deadly Sins","Immortal / life steal","Snatch","Fox Hunt","Immortality",1050,7.4,"spear","rush","c9c9d6","e8e8f0",5,""),
 ("king","KING","King","Seven Deadly Sins","Ranged / floating","Chastiefol Guard","Sunflower","Fairy King Wings",900,7.0,"spear","wave","7bc96f","c78a3c",3,""),
 ("escanor","ESCANOR","Escanor","Seven Deadly Sins","Power / time of day","Cruel Sun","Divine Sword Escanor","The One",1150,6.8,"sword","orb","ff9d00","3a2a1a",0,""),
 # Tokyo Revengers
 ("mikey","MIKEY","Manjiro \"Mikey\" Sano","Tokyo Revengers","Kicks / very fast","Invincible Kick","Toman Leader Combo","Black Impulse",1100,8.0,"fist","rush","f0d68a","efe0b0",5,""),
 ("draken","DRAKEN","Ken \"Draken\" Ryuguji","Tokyo Revengers","Power / grabs","Dragon Strike","Vice-Captain Combo","Full Fighting Spirit",1200,6.9,"fist","rush","2a2a2a","e3c860",5,""),
 ("takemichi","TAKEMICHI","Takemichi Hanagaki","Tokyo Revengers","Endurance / never stays down","Headbutt Counter","Never Give Up","Future Sight",1150,7.0,"fist","counter","f5d042","f0c84a",2,""),
 ("baji","BAJI","Keisuke Baji","Tokyo Revengers","Aggressive brawler","Spin Kick","First Division Rush","Wild Mode",1100,7.6,"fist","rush","1a1a1a","15151a",5,""),
]
# neutral test-model tints: one hue family per series, varied per slot (not character outfits)
import colorsys
HUE = {"Demon Slayer": .03, "Jujutsu Kaisen": .76, "My Hero Academia": .38, "Blue Exorcist": .6, "Seven Deadly Sins": .12, "Tokyo Revengers": .97}
cnt = {}
out = []
for r in R:
    r = list(r); i = cnt.get(r[3], 0); cnt[r[3]] = i + 1
    h = HUE[r[3]] + (i - 2.5) * .018
    c1 = colorsys.hsv_to_rgb(h % 1, .75, .55 + .12 * (i % 3)); c2 = colorsys.hsv_to_rgb(h % 1, .35, .95)
    r[12] = "%02x%02x%02x" % tuple(int(v * 255) for v in c1); r[13] = "%02x%02x%02x" % tuple(int(v * 255) for v in c2)
    out.append(r)
lines = ["|".join(str(x) for x in r) for r in out]
txt = HEADER + "\n".join(lines) + "\n"
open(os.path.join(ROOT, "roster.txt"), "w").write(txt)
esc = txt.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n\"\n\"")
open(os.path.join(ROOT, "src", "roster_default.c"), "w").write('const char roster_default[] =\n"' + esc + '";\n')
print(len(R), "fighters")
