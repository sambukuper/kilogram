// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#pragma once

#define ICON(name, value) const auto name##_ICON = QStringLiteral(value)

namespace AyuAssets {

ICON(DEFAULT, "default");
ICON(BLUE, "blue");
ICON(BLACK, "black");
ICON(GREEN, "green");
ICON(PURPLE, "purple");
ICON(INVERTED, "inverted");
ICON(CORAL, "coral");
ICON(ALT, "alt");
ICON(DISCORD, "discord");
ICON(SPOTIFY, "spotify");
ICON(EXTERA, "extera");
ICON(NOTHING, "nothing");
ICON(BARD, "bard");
ICON(YAPLUS, "yaplus");
ICON(WIN95, "win95");
ICON(CHIBI, "chibi");
ICON(CHIBI2, "chibi2");
ICON(EXTERA2, "extera2");
ICON(FUN_SUNGLASSES, "fun-sunglasses");
ICON(FUN_SUNGLASSES_ORANGE, "fun-sunglasses-orange");
ICON(FUN_SANTA, "fun-santa");
ICON(FUN_SANTA_GREEN, "fun-santa-green");
ICON(FUN_CAT, "fun-cat");
ICON(FUN_CAT_PINK, "fun-cat-pink");
ICON(FUN_CROWN, "fun-crown");
ICON(FUN_CROWN_BLACK, "fun-crown-black");
ICON(FUN_PIRATE, "fun-pirate");
ICON(FUN_HEADPHONES, "fun-headphones");
ICON(FUN_MASCOT, "fun-mascot");
ICON(FUN_BATGIRL, "fun-batgirl");
ICON(FUN_DEMON, "fun-demon");
ICON(FUN_DEMON_TG, "fun-demon-tg");
ICON(FUN_DEMON_TGCOLORS, "fun-demon-tgcolors");

void loadAppIco();
QString appIcoPath();

QImage loadPreview(const QString& name);

QImage mascotImage();

QString currentAppLogoName();
QImage currentAppLogo();
QImage currentAppLogoPad();

}
