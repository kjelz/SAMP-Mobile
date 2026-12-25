[33mcommit ed6f9d26f238c45b6042489648c9867458b17588[m[33m ([m[1;36mHEAD[m[33m -> [m[1;32mGTA-2.10[m[33m, [m[1;31morigin/GTA-2.10[m[33m)[m
Author: kjelz <kjelz@users.noreply.github.com>
Date:   Fri Dec 25 12:21:06 2026 +0700

    Add CEF WebView and seamless loading

 app/src/main/cpp/samp/game/hooks.cpp               |   11 [32m+[m
 .../main/cpp/samp/gui/samp_widgets/buttonpanel.cpp |  417 [32m+[m[31m-[m
 .../main/cpp/samp/gui/samp_widgets/buttonpanel.h   |   27 [32m+[m[31m-[m
 app/src/main/cpp/samp/gui/samp_widgets/chat.cpp    |    2 [32m+[m[31m-[m
 app/src/main/cpp/samp/java/jniutil.cpp             |   68 [32m+[m
 app/src/main/cpp/samp/java/jniutil.h               |   12 [32m+[m[31m-[m
 app/src/main/cpp/samp/net/netgame.cpp              |   78 [32m+[m
 app/src/main/cpp/samp/net/netgame.h                |    2 [32m+[m
 app/src/main/java/com/samp/mobile/game/SAMP.java   |  107 [32m+[m[31m-[m
 .../java/com/samp/mobile/game/ui/CefManager.java   |  178 [32m+[m
 .../mobile/launcher/fragments/HomeFragment.java    |    2 [32m+[m[31m-[m
 app/src/main/res/layout/fragment_home.xml          |    2 [32m+[m[31m-[m
 box_find.txt                                       |   40 [32m+[m
 bp_dump.txt                                        |  108 [32m+[m
 chat_dump.txt                                      | 1262 [32m+++++[m
 loading_dump.txt                                   | 5436 [32m++++++++++++++++++++[m
 netgame_dump.txt                                   | 1187 [32m+++++[m
 radar_dump.txt                                     | 2229 [32m++++++++[m
 18 files changed, 11081 insertions(+), 87 deletions(-)

[33mcommit 603d7914a866f9c63555ccef22b86749ac003c9c[m
Author: kjelz <kjelz@users.noreply.github.com>
Date:   Thu Dec 24 22:44:26 2026 +0700

    Fix chat word-wrap, font size, and remove old bottom-left radar border

 app/src/main/cpp/samp/gui/samp_widgets/chat.cpp | 232 [32m+++++++++++++++++++++[m[31m---[m
 app/src/main/cpp/samp/gui/samp_widgets/chat.h   |  38 [32m+[m[31m---[m
 app/src/main/cpp/samp/gui/samp_widgets/hud.cpp  |  19 [31m--[m
 3 files changed, 217 insertions(+), 72 deletions(-)
