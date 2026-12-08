// OPPO Music menu: texts, 12 languages in Setup's order (Setup's language index, GW(0x14)):
// en de fr es it sv nl pl zh-CN zh-TW ja ru. English and French so far; the others show English.
// On / Off / Exit are Oppo's own strings (osdmsg.bin 1553 / 1554 / 1481), translated by Oppo.
#define NLANG 12
#define L2(en, fr) { en, en, fr, en, en, en, en, en, en, en, en, en }

// the category: menu.conf's label, else the app's name (app=music: OPPO USB Music; app=dac or none: the OPPO DAC 7.1
// app), then ", player patch <version>" on its help line
static const u16 *const T_CAT_MUSIC[NLANG] = L2(u"OPPO Music", u"OPPO Music");
static const u16 *const T_CAT_DAC[NLANG] = L2(u"USB DAC 7.1", u"USB DAC 7.1");
// the Home menu's 8th tile (app=music only): the app's name, the same in every language
static const u16 T_TILE[] = u"OPPO Music";
static const u16 T_EMBY[] = u"Emby";                  /* the Emby tile (Favourites replaced, emby.conf) */
static const u16 *const T_CATHELP[NLANG] = L2(u", player patch ", u", patch du lecteur ");

static const u16 *const T_LABEL[NOPT][NLANG] = {
    L2(u"USB DAC Multichannel", u"Multicanal USB DAC"),
    L2(u"Signal Info (vidinfo)", u"Infos signal (vidinfo)"),
    L2(u"Boot Message", u"Message au démarrage"),
    L2(u"Automatic Updates", u"Mises à jour auto"),
    L2(u"Check for Updates", u"Chercher une mise à jour"),
    L2(u"Restart the Patch", u"Relancer le patch"),
    L2(u"Patch Version", u"Version du patch"),
    L2(u"USB DAC Firmware", u"Firmware de l’USB DAC"),
    L2(u"Update Server", u"Serveur des mises à jour"),   /* app=music: T_SRV_MUSIC */
    L2(u"OPPO Music", u"OPPO Music"),               /* app=music: the TV page */
};
static const u16 *const T_SRV_MUSIC[NLANG] = L2(u"OPPO Music Server", u"Serveur OPPO Music");
static const u16 *const T_HELP[NOPT][NLANG] = {
    L2(u"5.1 / 7.1 sound on the USB DAC input (DAC 7.1 firmware)",
       u"Son 5.1 / 7.1 sur l’entrée USB DAC (firmware DAC 7.1)"),
    L2(u"What the DAC receives, for the apps that show it",
       u"Ce que reçoit le DAC, pour les applis qui l’affichent"),
    L2(u"At start-up, a short message: the patch is loaded",
       u"Au démarrage, un court message : le patch est chargé"),
    L2(u"At each start, look for a newer patch",
       u"À chaque démarrage, chercher un patch plus récent"),
    L2(u"Look for a newer patch now",
       u"Chercher maintenant un patch plus récent"),
    L2(u"Apply multichannel again and restart vidinfo",
       u"Réappliquer le multicanal et relancer vidinfo"),
    L2(u"Version of the player patch on this player",
       u"Version du patch installé sur ce lecteur"),
    L2(u"The USB DAC's XMOS receiver (3.x: multichannel)",
       u"Récepteur XMOS de l’USB DAC (3.x : multicanal)"),
    L2(u"Server this patch updates from",
       u"Serveur d’où viennent les mises à jour du patch"),
    L2(u"OPPO Music on the TV, full screen (Return: back)",
       u"OPPO Music sur la télé, en plein écran (Retour : revenir)"),
};
static const u16 *const T_OPEN[NLANG] = L2(u"Open", u"Ouvrir");
// the vidinfo row when oppo-dv-mkv's vidinfo serves port 8436: ours never starts then, so the row is read-only
static const u16 *const T_VIDDV[NLANG] = L2(u"Provided by oppo-dv-mkv: nothing to set here",
                                            u"Fourni par oppo-dv-mkv : rien à régler ici");
static const u16 *const T_START[NLANG] = L2(u"Start", u"Lancer");
static const u16 *const T_REQ[NLANG] = L2(u"requested...", u"demandé...");
static const u16 *const T_RUNNING[NLANG] = L2(u"running...", u"en cours...");
static const u16 *const T_ACTIVE[NLANG] = L2(u"active", u"actif");
static const u16 *const T_INACTIVE[NLANG] = L2(u"inactive", u"inactif");
static const u16 *const T_UNSUP[NLANG] = L2(u"not supported", u"non pris en charge");
static const u16 *const T_PATCH[NLANG] = L2(u"this patch", u"ce patch");
static const u16 *const T_STOPPED[NLANG] = L2(u"Stopped", u"Arrêté");
static const u16 *const T_OTHER[NLANG] = L2(u"other", u"autre");
static const u16 *const T_NONE[NLANG] = L2(u"none", u"aucun");
// results of the actions (the helper writes a code: update ok <v> | new <v> | failed | unreached; restart ok | failed)
static const u16 *const T_UPTODATE[NLANG] = L2(u"Up to date", u"À jour");
static const u16 *const T_UPDATED[NLANG] = L2(u"Updated", u"Mis à jour");
static const u16 *const T_NOANSWER[NLANG] = L2(u"No answer", u"Pas de réponse");
static const u16 *const T_FAILED[NLANG] = L2(u"Failed", u"Échec");
static const u16 *const T_DONE[NLANG] = L2(u"Done", u"Fait");
// the boot message (patch 1.5.1): line 1 the category's name (as above), then " · patch <version>"; line 2 only when
// a part of the patch failed, "<part> (error <n>)"
static const u16 *const T_BM_PATCH[NLANG] = L2(u" · patch", u" · patch");
static const u16 *const T_BM_ROW[NLANG] = L2(u"Setup row unavailable", u"menu Setup indisponible");
static const u16 *const T_BM_TILE[NLANG] = L2(u"tile unavailable", u"tuile indisponible");
static const u16 *const T_BM_ERR[NLANG] = L2(u" (error ", u" (erreur ");
static const u16 *const T_BM_FAV[NLANG] = L2(u"Emby tile unavailable", u"tuile Emby indisponible");
