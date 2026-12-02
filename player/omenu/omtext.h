// OPPO Music menu: texts, 12 languages in Setup's order (Setup's language index, GW(0x14)):
// en de fr es it sv nl pl zh-CN zh-TW ja ru. English and French so far; the others show English.
// On / Off / Exit are Oppo's own strings (osdmsg.bin 1553 / 1554 / 1481), translated by Oppo.
#define NLANG 12
#define L2(en, fr) { en, en, fr, en, en, en, en, en, en, en, en, en }

// the category: menu.conf's label, else the app's name (app=music: OPPO USB Music; app=dac or none: the OPPO DAC 7.1
// app), then ", player patch <version>" on its help line
static const u16 *const T_CAT_MUSIC[NLANG] = L2(u"OPPO Music", u"OPPO Music");
static const u16 *const T_CAT_DAC[NLANG] = L2(u"USB DAC 7.1", u"USB DAC 7.1");
static const u16 *const T_CATHELP[NLANG] = L2(u", player patch ", u", correctif du lecteur ");

static const u16 *const T_LABEL[NOPT][NLANG] = {
    L2(u"Channels 3-8", u"Canaux 3 à 8"),
    L2(u"Signal Info (vidinfo)", u"Infos signal (vidinfo)"),
    L2(u"Automatic Updates", u"Mises à jour auto"),
    L2(u"Check for Updates", u"Chercher une mise à jour"),
    L2(u"Restart the Patch", u"Relancer le correctif"),
    L2(u"Patch Version", u"Version du correctif"),
    L2(u"USB DAC Firmware", u"Firmware de l’USB DAC"),
    L2(u"Update Server", u"Serveur des mises à jour"),   /* app=music: T_SRV_MUSIC */
};
static const u16 *const T_SRV_MUSIC[NLANG] = L2(u"OPPO Music Server", u"Serveur OPPO Music");
static const u16 *const T_HELP[NOPT][NLANG] = {
    L2(u"Only acts on the USB DAC input with the DAC 7.1 firmware; other sources are unchanged",
       u"Actif seulement sur l’entrée USB DAC avec le firmware DAC 7.1 ; les autres sources ne changent pas"),
    L2(u"Says over HTTP (port 8436) what the USB input and the DAC get, for apps that show it",
       u"Indique en HTTP (port 8436) ce que reçoivent l’entrée USB et le DAC, pour les applis qui l’affichent"),
    L2(u"At each start, ask the patch's server for a newer version",
       u"À chaque démarrage, demander au serveur du correctif une version plus récente"),
    L2(u"Ask the patch's server now for a newer version",
       u"Demander maintenant au serveur du correctif une version plus récente"),
    L2(u"Apply channels 3-8 again and restart this patch's vidinfo",
       u"Réappliquer les canaux 3 à 8 et relancer le vidinfo du correctif"),
    L2(u"Version of the player patch installed on this player",
       u"Version du correctif installé sur ce lecteur"),
    L2(u"Firmware of the USB DAC's XMOS receiver (3.x: multichannel)",
       u"Firmware du récepteur XMOS de l’USB DAC (3.x : multicanal)"),
    L2(u"Server this patch updates from",
       u"Serveur d’où viennent les mises à jour du correctif"),
};
static const u16 *const T_START[NLANG] = L2(u"Start", u"Lancer");
static const u16 *const T_REQ[NLANG] = L2(u"requested...", u"demandé...");
static const u16 *const T_RUNNING[NLANG] = L2(u"running...", u"en cours...");
static const u16 *const T_ACTIVE[NLANG] = L2(u"active", u"actif");
static const u16 *const T_INACTIVE[NLANG] = L2(u"inactive", u"inactif");
static const u16 *const T_UNSUP[NLANG] = L2(u"not supported", u"non pris en charge");
static const u16 *const T_PATCH[NLANG] = L2(u"this patch", u"ce correctif");
static const u16 *const T_STOPPED[NLANG] = L2(u"stopped", u"arrêté");
static const u16 *const T_OTHER[NLANG] = L2(u"other", u"autre");
static const u16 *const T_NONE[NLANG] = L2(u"none", u"aucun");
