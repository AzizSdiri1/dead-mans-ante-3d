// What the opponents say: when they sit down, when a hand hurts, when it does not, when they lose, when they win. And how deep their voice is.
typedef struct { const char *hello, *ouch, *meh, *lost, *won; uint8_t voice; } Talk;
static const Talk TALK[SPR_B_COUNT] = {
    {"Fresh hands... to nibble.", "Ow. That was my good rib.", "I have dug up better.", "Back... into the dirt...", "Two cards for me. And you.", 95}, // ghoul
    {"The spades belong to me.", "Light! You brought light!", "You cannot hurt a shadow.", "Morning... already?", "The dark keeps you now.", 70}, // shade
    {"I burn hearts for warmth.", "HA! That one stung!", "Is it cold in here?", "Hell will hear of this!", "Straight down you go.", 75}, // hellion
    {"I have waited 3000 years.", "My wrappings!", "Dust. All dust.", "Finally... some sleep.", "Join me in the sand.", 62}, // mummy
    {"Mud remembers everyone.", "The roots felt that.", "Clubs rot. So will you.", "Sinking... sinking...", "The bog is still hungry.", 55}, // bog
    {"Kings? Queens? Appetizers.", "You drew blood. My line.", "How... anemic.", "The sun... draw the curtain!", "Exquisite. A little salty.", 105}, // vampire
    {"I have seen this hand before.", "MY EYE!", "Predictable.", "I did not... see that...", "I saw this coming.", 80}, // watcher
    {"Bigger pit. Bigger bill.", "GOOD. MORE.", "A spark. How cute.", "I will be back. BIGGER.", "Into the pit.", 48}, // fiend
    {"One hand. One swing.", "...hm.", "Hold still.", "My own... axe...", "Next.", 52}, // exec
    {"...five. Always five.", "Crack.", "...", "Crumbling... at last.", "Stand here. Forever.", 66}, // statue
    {"Your hand looks... smaller.", "Bravo! Encore!", "The crowd is yawning.", "Curtain... falls...", "What a performance.", 115}, // phantom
    {"You will throw nothing away.", "So full... of pain.", "Crumbs.", "Finally... full...", "I ate the rest of you.", 125}, // hungry
    {"Half of you is mine already.", "The armour rings!", "It passed right through.", "I am... released...", "Now you are half as well.", 72}, // spectre
    {"Pay up, pay up, pay up!", "Hey! That is cheating!", "Hee hee! Pathetic!", "I want a rematch! And a dollar!", "Finders keepers!", 170}, // imp
    {"Every hand costs you a lesson.", "My phylactery!", "I forgot more than you know.", "This is... not in the book.", "You are a slow learner.", 88}, // lich
    {"One dish. All night.", "Mmmf! Spicy!", "Is that the starter?", "Too... much...", "Burp.", 58}, // glutton
    {"Three cardsss at a time.", "SSSSS!", "You tickle.", "Unravelling...", "Swallowed whole.", 130}, // serpent
    {"I know those cards. I died to them.", "Good. Harder!", "I have had worse in the back.", "Again... I die again...", "Now you walk with me.", 68}, // revenant
    {"Everybody pays the ferry.", "My coins!", "That will not cover the fare.", "The crossing... is free...", "No change given.", 78}, // toll
    {"Do not look at their faces.", "The veil slipped!", "I feel nothing.", "See me... as I was...", "Cover your eyes now.", 120}, // shrouded
    {"I always win. Eventually.", "Interesting.", "Tick. Tock.", "Impossible. ...Well played.", "Right on time.", 50}, // death
    {"Pull up a chair, fresh meat.", "Hey! I need that bone!", "My dog plays better.", "Aw, shucks. I fold.", "Beaten by a bag of bones!", 110}, // skel
    {"Kneel, or ante up.", "You dare?", "Is that your best?", "My crown... takes it...", "The throne stays mine.", 64}, // wight
};
