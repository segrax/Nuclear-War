/* data.c: the constant tables declared in data.h (verbatim from the DATA hunk). */
#include "data.h"

const short AI_DELTA_BUILD[15] = { 0, -40, 60, -20, 20, 0, -40, 60, -20, 20, 0, -40, 60, -20, 20 };

const short AI_DELTA_DEFENSE[15] = { -100, 100, -200, 100, 200, -50, 300, -100, 100, 100, 300, 500, -500, 0, 100 };

const short AI_DELTA_OTHER_PROPAGANDA[15] = { 3, 4, 2, 1, 1, 1, 2, -2, 0, 0, -1, 0, -2, -1, -1 };

const short AI_DELTA_OTHER_STRUCK[15] = { 2, 1, 3, 0, 0, 0, -1, 1, -1, 1, -2, -3, -1, -1, -1 };

const short AI_DELTA_VICTIM_PROPAGANDA[15] = { 3, 6, 1, 4, 3, 3, 6, 1, 4, 3, 3, 6, 1, 4, 3 };

const short AI_DELTA_VICTIM_STRUCK[15] = { 4, 2, 6, 3, 3, 4, 2, 6, 3, 3, 4, 2, 6, 3, 3 };

const short AI_DRIFT_FRIENDLY[25] = { -5, 5, -5, 10, 2000, -20, 10, -20, 20, -10, 10, 10, -5, 30, 20, 20, -5, 10, -5, 5, 30, 10, 20, -30, 2000 };

const short AI_DRIFT_HOSTILE[25] = { 20, 30, -40, -20, 2000, 10, 20, -10, -10, -20, -5, 5, -5, 10, -10, 30, -10, 5, 20, -5, 30, 30, 30, 30, 2000 };

const short AI_DRIFT_NEUTRAL[25] = { 5, -20, 5, -5, 2000, -10, 5, -10, -5, 5, -5, 20, -10, 20, -10, 5, -5, 10, -5, 5, 10, -10, 10, -20, 2000 };

const short AI_PROPAGANDA_PCT[25] = { 5, 0, 100, 30, 60, 15, 5, 94, 40, 50, 80, 10, 90, 35, 50, 50, 5, 80, 40, 60, 30, 0, 70, 50, 33 };

const short AI_UNUSED_PCT[5] = { 90, 80, 100, 50, 100 };

const short AI_WEAPON_PCT[25] = { 95, 100, 0, 70, 40, 85, 95, 6, 60, 50, 20, 90, 10, 65, 50, 50, 95, 20, 60, 40, 70, 100, 30, 50, 67 };

const unsigned char AUDIO_CHANNEL_MAP[4] = { 1, 8, 2, 4 };

const unsigned char AUDIO_CHANNEL_MAP_ALT[4] = { 2, 4, 1, 8 };

const short BIG512_CHUNK_SIZES[5] = { 7914, 7234, 6902, 6480, 6303 };

const short BIGEXP_CHUNK_SIZES[5] = { 11991, 9918, 7386, 7562, 10197 };

const short BIGTILES_CHUNK_SIZES[5] = { 12358, 12483, 10245, 11043, 9843 };

const char *const BOMBER_NAMES[2] = {
    "Nuclear Postman",
    "Grim Reaper",
};

short CELL32_OFFSETS[60] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const short CITY_X[25] = {
    26, 80, 125, 20, 82, 4, 68, 4, 73, 106, 209, 241, 249, 290, 302, 244, 299, 225, 223, 297, 130, 115, 130, 167,
    164,
};

const short CITY_Y[25] = {
    36, 20, 22, 64, 77, 136, 120, 172, 167, 170, 54, 37, 80, 72, 98, 117, 122, 137, 172, 167, 82, 107, 125, 109,
    130,
};

const unsigned char CTYPE_TABLE[130] = {
    0, 32, 32, 32, 32, 32, 32, 32, 32, 32, 48, 48, 48, 48, 48, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 144, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 12, 12, 12, 12, 12, 12,
    12, 12, 12, 12, 64, 64, 64, 64, 64, 64, 64, 9, 9, 9, 9, 9, 9, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 64, 64, 64, 64, 64, 64, 10, 10, 10, 10, 10, 10, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 64, 64, 64, 64, 32, 0,
};

const short DEFENCE_ANIM_FRAMES[7] = { 368, 372, 375, 460, 463, 466, 469 };

const short DEFENCE_ANIM_WIDTHS[7] = { 64, 48, 48, 48, 48, 48, 64 };

const short DEFENCE_ANIM_X[7] = { 122, 133, 137, 142, 146, 147, 148 };

const char *const DEFENCE_NAMES[2] = {
    "L.N.D.S",
    "MegaCannon",
};

const short DESOLATEMAP_CHUNK_SIZES[5] = { 7682, 7637, 5080, 4753, 4525 };

const unsigned short DESOLATE_END_PALETTE[32] = {
    0x0, 0x540, 0xa81, 0xc54, 0xd74, 0xe95, 0xfb7, 0xd00, 0xcb1, 0x100, 0x200, 0x400, 0x511, 0x722, 0x844, 0xa66,
    0xfe0, 0x101, 0x311, 0x422, 0x633, 0x744, 0x866, 0xa88, 0xccc, 0x111, 0x222, 0x333, 0x555, 0x666, 0x888, 0xfff,
};

const short DIP_CHUNK_SIZES[5] = { 6470, 5478, 4386, 3654, 3655 };

const short END_EXPLOSION_HEIGHT[10] = { 38, 64, 64, 112, 112, 128, 144, 160, 160, 144 };

const short END_EXPLOSION_TILE[10] = { 0, 3, 10, 80, 87, 0, 10, 160, 190, 360 };

const short END_EXPLOSION_WIDTH[10] = { 48, 112, 80, 112, 112, 160, 160, 160, 160, 160 };

const short END_EXPLOSION_X[10] = { 151, 113, 149, 111, 103, 81, 82, 81, 82, 82 };

const short END_EXPLOSION_Y[10] = { 43, 74, 78, 42, 39, 28, 16, 16, 16, 16 };

const short EXPMAP_CHUNK_SIZES[5] = { 3286, 1904, 1692, 5873, 1742 };

const short FACE_ICON_X[5] = { 45, 45, 296, 296, 0 };

const short FACE_ICON_Y[5] = { 5, 154, 5, 154, 0 };

const long FTOA_ROUND[17] = {
    -2147483583, -2147483584, -858993348, -1546188231, -2095944138, -776530382, -1480217809, -2043167700,
    -692088024, -1412663771, -1989124574, -605618914, -1343488485, -1933784296, -517074412, -1272653039,
    -1877115890,
};

const long FTOA_TEN = -1610612668;

const unsigned short GAME_PALETTE[32] = {
    0x0, 0x540, 0xa81, 0xc42, 0xe63, 0xe85, 0xfb7, 0xd00, 0xe40, 0xe81, 0xfd1, 0xfe8, 0x63, 0x83, 0x94, 0xb4, 0xd4,
    0x7e9, 0x417, 0x429, 0x44c, 0x67d, 0x8ae, 0xbdf, 0x333, 0x444, 0x666, 0x777, 0x888, 0xaaa, 0xddd, 0xfff,
};

const char HEX_DIGITS[17] = "0123456789abcdef";

const short LAUNCH_SITE_X[5] = { 57, 44, 260, 270, 143 };

const short LAUNCH_SITE_Y[5] = { 48, 152, 55, 150, 101 };

const char *const LEADER_EVENT_LINES[101] = {
    "I forgot.",
    "There can be only one!",
    "Blessed are the meek!",
    "Worse, how could it be worse.",
    "I am in control.",
    "Danger! Danger!",
    "We can rebuild it.",
    "Does my city glow at night?",
    "Foul!!!! He fouled me!!!",
    "Who's your buddy? I am!",
    "Ouch that hurt!",
    "Leave me alone.",
    "I don't want to talk.",
    "Who turned out the lights.",
    "Change your happy face!",
    "Smile at me!",
    "Frown at him!",
    "I'm flailing!",
    "Help! I need your help!",
    "Without you I will be killed!",
    "They want me to attack you.",
    "I'm so happy!",
    "I'm in over my head.",
    "You are truly feeble.",
    "You are a lucky lucky man.",
    "Propaganda usually fails.",
    "Its the only way to be sure.",
    "Nukes yield more.",
    "Nukes are risky business.",
    "I want the stork!",
    "Anything is better then an L5.",
    "Sky 'Scrapers are invincible.",
    "100 Megs or nothing!",
    "Can't take the Heat?",
    "Are you my friend?",
    "Be my friend.",
    "That was a poor move.",
    "Oh! Do it again! Please!",
    "Ah......No!",
    "Stay On Target!",
    "I'm Batman.",
    "Who is this Batman Fellow?",
    "Savoir Faire is everywhere.",
    "Here I come to save the day!",
    "I won't change my mind!",
    "Always expect the Unexpected.",
    "Lets work together.",
    "My dislike for you grows!",
    "Hey leave that city alone!",
    "Get your eyes off my city!",
    "Bombers use multiple payloads.",
    "Missiles are easier to kill.",
    "Mega Cannons kill all!",
    "100 Megatons hurts bad!",
    "Attack everyone.",
    "Anger no one.",
    "Everyone has a favorite city.",
    "Warmongers are easy.",
    "Never rely on chaos!",
    "400 Million will never happen.",
    "Get a highscore, win A prize.",
    "I am the Puppet Master.",
    "Hey? Who's whistling?",
    "Whos bad?",
    "May I help you?",
    "NW = ELH + JVC.",
    "Seen any good weights lately?",
    "Are aliens illegal?",
    "Pass the cow.",
    "Have any undesireables?",
    "Ever play Might And Magic?",
    "Send in your Registration card.",
    "Suggestions? Write us a letter.",
    "I've done worse than kill you.",
    "I've hurt you.",
    "Revenge is Best served cold.",
    "Well....I don't remember.",
    "Are we having fun yet?",
    "Play a game, get a message.",
    "Play a turn, get a message.",
    "Incoming!",
    "Fire in the hole!",
    "I'll be back!",
    "I know his name!",
    "What he said.",
    "I concur.",
    "Nuke 'em till they glow.",
    "Never mind.",
    "Go Goobers!",
    "I'm moving to L5.",
    "Kill the human!",
    "Don't know my own strength!",
    "Lets you and him fight!",
    "What a country!",
    "You MUST be kidding.",
    "Yes, I am picking on you.",
    "What goes around, comes around.",
    "The end is near!",
    "Whos your pal?",
    "The world will end in 5 minutes.",
    "That was a fatal mistake.",
};

const char *const LEADER_GENERIC_TAUNTS[66] = {
    "Stay on target!",
    "Go for the hill!",
    "Its better to burn out...",
    "I give up.",
    "You my friend, are hopeless.",
    "Barbarian.",
    "You are a nit.",
    "I bet you think thats funny!",
    "Not even a scratch!",
    "How dare you!",
    "It is time for retribution!",
    "You will pay for that.",
    "Thou shalt not win.",
    "I'll get you yet!",
    "Did you attack me?",
    "Please spare me!",
    "Mercy...Mercy!",
    "Now I am really mad!",
    "Was that really necessary.",
    "I will crush you like a bug!",
    "You couldn't harm a fly.",
    "That will hasten your fall.",
    "HAHAHAHAHAHAHA.",
    "I don't need that city anyway.",
    "You lied to me!",
    "Hrumph, Well I never!",
    "Are you my freind?",
    "You will die for that!",
    "Laugh now monkey boy!",
    "Time out! Time out!",
    "Leave me alone!",
    "Why'd you pick on me!?",
    "You dirty Rat!",
    "You'll pay for that.",
    "You shall be punished.",
    "I'll get you yet!",
    "Not even a scratch!",
    "Didn't bother me!",
    "Now you've got me mad.",
    "Go away!",
    "I WILL kill you!",
    "Watch it!",
    "I'm Batman.",
    "Always expect the unexpected!",
    "I expected that from you!",
    "You are lower than low!",
    "I should have known!",
    "'Tis A flesh wound!",
    "Nuke them instead!",
    "Prop them instead.",
    "No! Build! The end is near!",
    "My final strike will get you!",
    "My power is beyond you.",
    "We can still be friends.",
    "So this is what has come to!",
    "Draw!",
    "I know something you don't.",
    "Prepare to meet your maker.",
    "You should floss more often.",
    "Fire the Euclid Cannon!",
    "My ghost will haunt you.",
    "This is your last chance!",
    "Revenge is best served cold.",
    "Are we having fun yet?",
    "I'll be back!",
    "That was a fatal mistake.",
};

const char *const LEADER_NAMES[10] = {
    "Ron Raygun",
    "PM Satcher",
    "Infidel",
    "Jimi Farmer",
    "Khadaffy",
    "Tricky Dick",
    "Kookamamie",
    "Gorbachef",
    "Mao The Pun",
    "Ghanji",
};

const short LEADER_PERSONALITY[10] = { 1, 1, 0, 2, 3, 4, 3, 4, 0, 2 };

const char *const LEADER_PERSONAL_LINES[60] = {
    "I consulted my astrologer.",
    "Nancy! Oh Nancy!",
    "I want to press the button.",
    "I need a nap.",
    "Hug me with nuclear arms.",
    "I use awesome firepower.",
    "Who says I'm moody?",
    "I will reclaim our islands!",
    "My nation will prevail.",
    "I hate two-bit nations.",
    "What? Me an Iron Maiden?",
    "Would you like a cigar?",
    "Nukes stink!",
    "What missile crisis?",
    "Join me! Have a cigar.",
    "We are like neighbors.",
    "Would you like some refugees?",
    "Who's the infidel?",
    "Have a cookie my friend.",
    "My friends are my enemies.",
    "Now, Did I like you or not?",
    "I just want to help.",
    "Who says I'm crazed?!",
    "Just call me 'The Colonel'.",
    "Fitted sheets for everyone.",
    "Persecute dry cleaners!",
    "Fanatic! Me. HAHAHAHAHA!",
    "You'd look good in towels.",
    "Toga! Toga! Toga!",
    "Join me or die!",
    "I propogate better!",
    "This is pun!",
    "Be nice to me.",
    "Who me care?",
    "Care for a fortune cookie.",
    "Bide your time.",
    "It's all peanuts to me.",
    "Let's sign an accord.",
    "I'm everyones friend.",
    "Be nice to everyone!",
    "Propaganda has its limits.",
    "Help me!",
    "Lies..What Lies?",
    "Tapes..What Tapes?",
    "I am not a crook!",
    "I've been .. Never mind.",
    "Trust me!",
    "I'd never lie to You!",
    "Lies..Lies..Sweet little Lies.",
    "Love me or leave me!",
    "Glasnost or Bust!",
    "I'll reform, I promise!",
    "Die a horrible death!",
    "Your system is doomed!",
    "There is no need for struggle.",
    "Prosper through non-violence.",
    "Don't mess with 'The Ghanj'!",
    "No body props better!",
    "My prop never fails!",
    "Don't even think of nuking me",
};

const char *const LEADER_PERSONAL_TAUNTS[30] = {
    "You are the Evil Empire!",
    "It's bedtime for you, bozo!",
    "Run, but you can't hide!",
    "Ready the Royal Navy!",
    "Prepare for war!,We are not amused.",
    "Die Infidel!..Oops, Nevermind.",
    "I am realy mad at you.",
    "That burns my embers.",
    "Aha! I Knew it! Treachery!",
    "You crossed the Line of Death!",
    "I hope you like sheets.",
    "Time for another strike!",
    "You are The Great Evil!",
    "May all your nukes dud!",
    "That was not funny, enemy mine!",
    "My horde will get you!",
    "I will kill you with puns!",
    "I know how to handle threats!",
    "Please don't hurt me again.",
    "Oh no! Not the peanut farm!",
    "And they say I lie!",
    "That was an accident, Right?",
    "But we had an understanding!",
    "I wanted to be your friend!",
    "I will crush you!",
    "Come on! Trust me!",
    "Now I am distressed!",
    "Prepare to eat propaganda!",
    "That hurt you more than me.",
    NULL,
};

const short LEADER_PORTRAIT_INDEX[10] = { 0, 1, 6, 9, 4, 7, 2, 5, 3, 8 };

const short MISSILE_ARC_DX_LEFT_FALL[10] = { 5, 8, 6, 13, 13, 27, 25, 29, 33, 40 };

const short MISSILE_ARC_DX_LEFT_RISE[10] = { 4, 8, 7, 10, 12, 18, 33, 29, 33, 38 };

const short MISSILE_ARC_DX_RIGHT_FALL[10] = { 4, 7, 2, 2, 2, 4, 3, 2, 1, 0 };

const short MISSILE_ARC_DX_RIGHT_RISE[10] = { 11, 7, 8, 21, 10, 13, 22, 2, 14, 9 };

const short MISSILE_ARC_DY_LEFT_FALL[10] = { 0, 0, 0, 1, 1, 3, 4, 3, 3, 3 };

const short MISSILE_ARC_DY_LEFT_RISE[10] = { 15, 16, 18, 16, 17, 14, 10, 6, 5, 0 };

const short MISSILE_ARC_DY_RIGHT_FALL[10] = { 0, 0, 0, 1, 3, 3, 4, 3, 5, 16 };

const short MISSILE_ARC_DY_RIGHT_RISE[10] = { 15, 16, 18, 16, 15, 16, 14, 11, 6, 5 };

const short MISSILE_ARC_H_LEFT_FALL[10] = { 16, 16, 32, 32, 32, 32, 32, 16, 16, 16 };

const short MISSILE_ARC_H_LEFT_RISE[10] = { 32, 32, 32, 32, 32, 32, 32, 16, 16, 16 };

const short MISSILE_ARC_H_RIGHT_FALL[10] = { 16, 16, 32, 32, 32, 32, 32, 16, 16, 16 };

const short MISSILE_ARC_H_RIGHT_RISE[10] = { 32, 32, 32, 32, 32, 32, 32, 16, 16, 16 };

const short MISSILE_ARC_IMG_LEFT_FALL[10] = { 272, 274, 318, 320, 322, 324, 328, 296, 315, 257 };

const short MISSILE_ARC_IMG_LEFT_RISE[10] = { 240, 241, 242, 243, 245, 247, 249, 252, 254, 257 };

const short MISSILE_ARC_IMG_RIGHT_FALL[10] = { 273, 275, 319, 321, 323, 326, 330, 313, 332, 335 };

const short MISSILE_ARC_IMG_RIGHT_RISE[10] = { 280, 281, 282, 283, 285, 287, 289, 276, 293, 335 };

const short MISSILE_ARC_W_LEFT_FALL[10] = { 16, 16, 16, 16, 16, 32, 32, 32, 48, 48 };

const short MISSILE_ARC_W_LEFT_RISE[10] = { 16, 16, 16, 32, 32, 32, 48, 32, 48, 48 };

const short MISSILE_ARC_W_RIGHT_FALL[10] = { 16, 16, 16, 16, 16, 32, 32, 32, 48, 48 };

const short MISSILE_ARC_W_RIGHT_RISE[10] = { 16, 16, 16, 32, 32, 32, 48, 32, 48, 48 };

const char *const MISSILE_NAMES[4] = {
    "Carnage",
    "Gravedigger",
    "Deathbringer",
    "Pacifier",
};

const short MOOD_TONE_PITCH[5] = { -250, -100, 0, 300, 600 };

const char NAME_ENTRY_SPINNER[5] = "|/-\\";

const char *const PROTECTION_WORDS[28] = {
    "WELCOME",
    "THE",
    "TO",
    "THAN",
    "SYSTEM",
    "ADJACENT",
    "BOMBERS",
    "WASTED",
    "INFIDEL",
    "GLOBAL",
    "THE",
    "PORARIES",
    "WAS",
    "THE",
    "TIRED",
    "THIS",
    "BOMBERS",
    "MEGATONS",
    "AND",
    "DEFENSE",
    "THE",
    "THE",
    "AS",
    "FAILSAFE",
    "EVEN",
    "THOSE",
    "IN",
    "A",
};

const short SMALLEXP_CHUNK_SIZES[5] = { 4284, 4117, 3148, 2825, 3347 };

const short SMALLTILES_CHUNK_SIZES[5] = { 8017, 7617, 7247, 7818, 7388 };

const short SPACEMAP_CHUNK_SIZES[5] = { 2064, 681, 608, 5431, 613 };

const unsigned short SPACE_END_PALETTE[32] = {
    0x0, 0xfff, 0xfff, 0x721, 0xb32, 0xf42, 0xf85, 0xfb7, 0x12, 0x35, 0x48, 0x5c, 0x6f, 0x38f, 0x7af, 0xacf, 0x500,
    0xa00, 0xf00, 0xf30, 0xf71, 0xfa1, 0xfd1, 0xfe8, 0x322, 0x433, 0x644, 0x766, 0x977, 0xa99, 0xcbb, 0xfff,
};

short SPRITE_OFFSETS[500] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const short START_CHUNK_SIZES[5] = { 7643, 7199, 6289, 6243, 6356 };

const short UNUSED_CHUNK_SIZES[5] = { 6379, 6258, 6266, 5544, 6072 };

const char *const WELCOME_GREETINGS[48] = {
    "Good Luck!",
    "Best Wishes!",
    "Let the game begin!",
    "The end is near.",
    "The coin is tossed.",
    "The die is cast.",
    "Survive, if you can.",
    "Diplomacy Terminal #1.",
    "Your opponents await.",
    "Let the contest begin.",
    "Dawn is in 32 minutes.",
    "Everyone is here.",
    "All eyes are upon you.",
    "Do you have insurance?",
    "Your destiny awaits.",
    "Thermo Nuclear war?",
    "Alert stats: RED.",
    "All wings standing by.",
    "All systems are go.",
    "Are you ready?",
    "Can you take the heat.",
    "Got what it takes?",
    "Think you can surive?",
    "Go for the Hill!",
    "You have 1 credit.",
    "You don't have a chance.",
    "Can you get Highscore?",
    "Millions count on you.",
    "No turning back now.",
    "Think you can win?",
    "Can you save Cron?",
    "Good Morning.",
    "Good Afternoon.",
    "Good Evening.",
    "Good Day.",
    "Good Bye.",
    "I am fully functional.",
    "Terminal mode enabled.",
    "Terminal active.",
    "Everything is lit.",
    "Power up complete.",
    "Status: Green.",
    "This space for lease.",
    "Sequence initiated.",
    "Welcome aboard, Captain.",
    "All stations ready.",
    "You have the Con.",
    "Nuke em till they glow.",
};

const short WORLDMAP_CHUNK_SIZES[5] = { 6933, 6307, 4831, 4740, 4096 };

const short ZOOM_ORIGIN_X[5] = { 19, 3, 197, 197, 96 };

const short ZOOM_ORIGIN_Y[5] = { 19, 108, 35, 108, 81 };
