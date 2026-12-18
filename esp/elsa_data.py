"""Elsa Wolfsong's written dialogue (Hearthward - Quests.esp). Young (early twenties), Swedish, eager and sweet; bright, kind and a
little adoring of the hunter who teaches her, with a hint of Swedish phrasing ("Hej", "tack", "oj"). Spoken by the stock ElevenLabs
Voice Library voice "Malin" (see README). Emotion codes are the TRDT ones: 0 neutral, 3 fear, 4 sad, 5 happy, 6 surprise, 7 puzzled.

FOLLOW / MARRIAGE: her replies in the vanilla follower and marriage topics, keyed by the vanilla INFO each one is cloned from (the clone
keeps the vanilla conditions and fragment scripts; only the voice-type condition becomes "this is Elsa", so the vanilla framework does
the work: DialogueFollower, courting, the Temple of Mara wedding, spouse store, moving house). Silent INFOs have no entry.
"""
# vanilla INFO id (hex, no master byte) -> (her line, emotion, emotion value)
FOLLOW = {
    '0B0EE9': ("Yes! Yes, of course I'll come with you! I won't let you down, I promise. Lead the way!", 5, 60),
    '05C829': ("Oh... you already have someone with you. Maybe next time? I'll be right here.", 4, 30),
    '07A1EA': ("Oh. All right. I'll be at camp, practicing. Come back soon, okay?", 4, 35),
    '0E1567': ("Of course! Tell me what you need. I'm ready.", 5, 50),
    '07A1E8': ("Sure! Here, take a look at what I'm carrying. Take whatever is useful.", 5, 45),
    '07A1E9': ("I'll wait right here. Don't be too long, okay?", 0, 50),
    '07A1EB': ("Right behind you! I'll stay close.", 5, 55),
}
MARRIAGE = {
    # Amulet of Mara reaction, the arrangement line, goodbye line before the wedding
    '026B3E': ("That's the Amulet of Mara. Oh! You wear it so proudly. Is it... is it open to anyone? Even me?", 6, 60),
    '026B5B': ("You should arrange the ceremony at the Temple of Mara! I can't stop smiling, I am so happy.", 5, 70),
    '0CD87B': ("I'll see you at our wedding! Tack, my love, I can hardly wait.", 5, 75),
    # courting
    '074DE1': ("Well, yes. Of course I am! I have been hoping you would ask. Are you... interested in me?", 6, 60),
    '074DE3': ("It's settled, then! Oh, I'm so happy I could cry. We'll have each other, and the whole forest.", 5, 80),
    '074E26': ("Oh. Oh, I'm sorry. I should not have said anything. Please, forget I did?", 4, 55),
    # the wedding
    '075CAB': ("It's our wedding day! My heart is beating so fast. It feels like all of Skyrim is looking at just the two of us.", 5, 80),
    '075CAC': ("How could you? Please... just go.", 4, 70),
    '02E11A': ("We're married! Oj, I can hardly believe it. We should decide where to live, shouldn't we? You can always stay with me.", 5, 80),
    # married life
    '0479F5': ("It's a wonderful house, my love. If you don't mind, I'd like to start a little store. Something for me to do while you're out on the road.", 5, 65),
    '0C5D0B': ("Hej, my love! You're back! Tell me everything about your adventure!", 5, 75),
    '0C644A': ("Yes, my love? What do you need?", 5, 55),
    '0C57FB': ("Hej då, my love. Come back to me safe!", 5, 60),
    '0C57F1': ("Oh? Where would you like to live?", 7, 45),
    '0C57F7': ("I'll get everything ready and meet you there. Tack, my love!", 5, 65),
    '0C57F8': ("Our new home! I'll see you there, I can't wait.", 5, 75),
    '0C6447': ("Here, this is fresh! I'll make something new tomorrow, I promise.", 5, 60),
    '0D0652': ("We've made a little profit! Here, this is your share, my love.", 5, 60),
    # breaking up
    '074317': ("Please... just go. I can't look at you right now.", 4, 75),
    '074316': ("All right. Just because it's you, I'll try again.", 4, 45),
    '074318': ("I can't believe you're speaking to me, after what you did. You broke my heart.", 4, 80),
}
# her own topics. key -> (EDID of the topic, DIAL subtype, [lines]); conditions in build_quests_esp.py
HELLO = [  # greeting: not following / following / waiting
    ("Hej! Oh, it's you! I've been practicing every day. I hope you'll be proud of me.", 5, 65),
    ("Where to next? I'm so excited. Every day with you is an adventure!", 5, 65),
    ("Still right here, waiting for you! Take your time.", 5, 50),
]
IDLE = [
    ("Did you see how the snow catches the light? Back home we said it's the forest dreaming.", 5, 45),
    ("I keep thinking about the first wolf I tracked with you. My heart was pounding so loudly!", 5, 55),
    ("Hmm hmm... oh! Sorry, was I humming? I do that when I'm happy.", 5, 45),
    ("I wonder if the deer are near. Shall we look? Only to look, of course!", 5, 50),
    ("I practiced my knots last night. The rope kept winning, but I'm getting closer!", 5, 50),
    ("Do you think the wolves know we're friends now? I like to think so.", 5, 45),
]
ATTACK = [
    ("Not today!", 1, 55), ("Stay behind me!", 1, 55), ("For the hunt!", 1, 60), ("I've got you!", 1, 55), ("Here they come!", 3, 60), ("Take cover!", 3, 60),
]
HIT = [("Ow!", 3, 60), ("Ah, that hurt!", 3, 60), ("Not like that!", 1, 55)]
LESSON = {  # HW_ElsaLine value -> line (the DLL sets the global and has her Say the topic)
    1: ("Skinning, then? Yes, I'm ready. Show me where to cut, and I'll watch every move you make.", 5, 55),
    2: ("Like this? Oh, that came away so cleanly! You're a wonderful teacher.", 5, 70),
    3: ("I hit it! Did you see? Right in the middle! Thank you for being so patient with me.", 5, 75),
    4: ("Journeyman? Me? Oh... tack, tack! I mean, thank you. I'll make you proud, I swear.", 6, 80),
}

# 0.53.15 expanded follower, camp trade, talk/lore, goodbye and extra random lines (FormIDs 0x890..0x8C1)
RECRUIT_OWN = [
    ("Say no more! My bow is strung and my pack is ready. Lead the way!", 5, 70),
    ("It looks like you already have someone watching your back. Come find me at camp if you ever need my bow!", 0, 50),
]
CAMP_TRADE = [
    ("Of course! Let's see what we've got—always good to keep our gear sharp.", 5, 55),
]
TALK_INTRO = [
    ("Of course! What's on your mind?", 5, 55),
]
TALK_PAST = [
    ("I grew up in a tiny timber village north of Falkreath. My grandfather taught me to read tracks in the mud before I could even string a hunting bow. When I heard a real hunter had built a camp out here, I packed my cloak and walked three days to find you.", 5, 55),
    ("Back home, everyone wanted me to mend nets or tend the hearth. Nothing wrong with that, of course—I just always felt more myself under the pines, listening to the wind. Leaving was scary, but finding this camp made every mile worth it.", 5, 50),
]
TALK_CAMP = [
    ("Honestly? It feels more like home than anywhere I've ever been. Good fire, fresh air, and no jarl's guards telling you where you can and can't pitch a tent. I still can't believe I get to stay here.", 5, 65),
    ("I love it here. Even on freezing mornings, waking up to the smell of pine smoke and roasting venison beats any inn in Skyrim. Just say the word if you need me to keep the fire going.", 5, 60),
]
TALK_WOLF = [
    ("At first I kept one hand on my dagger whenever he trotted past! Now he nudges my knee for scraps whenever I'm cutting jerky. I've never seen a wolf so loyal—he'd walk into Oblivion for you.", 5, 65),
    ("He's a good boy, even if he steals my spot closest to the fire every night. Honestly, knowing he's watching the perimeter lets me sleep a whole lot easier out in the wilds.", 5, 60),
]
TALK_WILDS = [
    ("Always watch the wind before you nock an arrow. A stag will smell you from half a ridge away if you're upwind, no matter how quietly you step.", 0, 55),
    ("If you spot fresh sabre cat prints, look up before you look ahead. They love ledges and fallen trunks—learned that one the hard way near Whiterun.", 0, 55),
    ("Don't rush the skinning knife. My grandfather used to say a hasty cut ruins a pelt faster than a bad shot. Take a breath, keep the blade flat, and let the edge do the work.", 0, 50),
]
TALK_MOOD_FOLLOW = [
    ("Better than ever! My boots are soaked and my shoulders ache from this pack, and I wouldn't trade it for a palace in Solitude.", 5, 70),
    ("Keeping up just fine! Just point me at whatever needs an arrow, and try not to leave me behind if a bear shows up.", 5, 60),
]
TALK_MOOD_CAMP = [
    ("Doing great! I've been fletching spare arrows and keeping my bowstring waxed. Whenever you're ready to head back out, I'm right here.", 5, 60),
    ("Peaceful out here today. I've been practicing my draw and listening to the birds. Still, camp's always better when you're back.", 5, 55),
]
GOODBYE_FOLLOW = [
    ("Right behind you.", 5, 50),
    ("Lead on, hunter.", 5, 55),
    ("Watch the treeline—I've got your back.", 5, 55),
]
GOODBYE_CAMP = [
    ("Safe hunting out there!", 5, 60),
    ("Don't stay away too long.", 5, 50),
    ("I'll keep the fire warm for you.", 5, 55),
]
HELLO_EXTRA_WAIT = [
    ("Ready to move whenever you are!", 5, 55),
    ("Kept an eye on the trail while you were gone. All quiet.", 0, 50),
    ("Good to see you back! My legs were starting to get stiff.", 5, 60),
]
HELLO_EXTRA_FOLLOW = [
    ("Need my bow, or just want to talk?", 5, 55),
    ("What's the plan, chief? I'm ready for anything.", 5, 60),
    ("Good day for a hunt, isn't it?", 5, 60),
]
HELLO_EXTRA_CAMP = [
    ("Welcome back to camp! Catch anything good out there?", 5, 65),
    ("Hej! I just finished waxing my bowstring. Need anything?", 5, 60),
    ("Oh, good—you're back! The fire's warm if you need a rest.", 5, 60),
]
IDLE_EXTRA_FOLLOW = [
    ("Look at those peaks. You could walk Skyrim for ten lifetimes and never see every valley.", 5, 50),
    ("Shh—wait. No, just a rabbit in the brush. My eyes are getting sharper, I swear!", 5, 55),
    ("If your pack gets too heavy, hand some of it over. I'm stronger than I look!", 5, 55),
    ("Did you see that hawk circling overhead? Grandfather always said that means good hunting ahead.", 5, 50),
    ("My fingers are freezing, and I'm still grinning. This beats village chores every day of the week.", 5, 60),
    ("Let me know when we make camp tonight—I've been meaning to try a new way of seasoning venison.", 5, 55),
]
IDLE_EXTRA_CAMP = [
    ("Two feathers straight, one a little crooked... eh, it'll still fly true enough.", 5, 45),
    ("Nothing like the crackle of pine logs to clear your head.", 5, 45),
    ("I should sharpen my skinning knife again before the next hunt.", 0, 45),
    ("Funny how quiet the forest gets right before dusk. I love it.", 5, 50),
    ("Wonder what kind of tracks we'll find out there tomorrow.", 5, 50),
]
ATTACK_EXTRA = [
    ("Eyes on me!", 1, 60),
    ("Arrow's coming!", 1, 60),
    ("You picked the wrong hunters!", 1, 65),
    ("Stand your ground!", 1, 60),
]
HIT_EXTRA = [
    ("Ugh, I'm fine—keep going!", 1, 60),
    ("Watch it!", 1, 60),
    ("That's going to leave a mark!", 3, 60),
]
