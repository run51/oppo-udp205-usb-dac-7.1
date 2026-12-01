/* OPPO DAC 7.1 for Windows: the page. Talks to the app on this PC (/api/…); everything shown comes from it. */
(function () {
  'use strict';

  // ---------------------------------------------------------------------------------------------- texts
  var I18N = {
    fr: {
      dv_title: 'Lecture et tampons', dv_idle: 'Rien ne joue', dv_streaming: 'Lecture en cours', dv_via: '%s par Windows, %s en ASIO',
      dv_usb: 'Mode USB', dv_usb_d: 'Plus le tampon est grand, plus la lecture est sûre (pas de craquements) et plus la latence augmente. Pour de la musique, « Sûr » ou plus ne coûte rien.',
      dv_asio_buf: 'Tampon ASIO', dv_asio_d: 'Pour JRiver, foobar2000… en ASIO. Automatique convient presque toujours.', dv_auto: 'Automatique', dv_samples: '%s échantillons', dv_min: 'Minimum à %s : %s échantillons.', dv_small: 'Ce tampon ASIO est plus petit que le minimum pour ce mode USB et cette fréquence : risque de craquements.',
      dv_buf_set: 'Réglé.', um_1: 'Latence minimale', um_2: 'Latence basse', um_4: 'Standard', um_8: 'Détendu', um_12: 'Fiable', um_16: 'Sûr', um_32: 'Très sûr',
      dv_clock_bad: 'L’horloge du DAC n’est pas verrouillée : le son peut couper. Débranchez et rebranchez le câble USB.',
      dv_vol_low: 'Le volume du DAC est baissé ou coupé sur : %s. Ce n’est pas le rôle du DAC (l’ampli règle les niveaux) et un canal coupé ne sonne plus.', dv_all0: 'Tout remettre à 0 dB', dv_all0_ok: 'Volume du DAC remis à 0 dB partout.', dv_asio_busy: 'Une lecture ASIO est en cours : le format ne peut pas changer.',
      dv_ch: 'avant gauche|avant droite|centre|caisson|surround gauche|surround droite|arrière gauche|arrière droite', dv_master: 'général',
      nav_home: 'Tableau de bord', nav_setup: 'Assistant', nav_sound: 'Son et canaux', nav_signal: 'Signal',
      nav_oppo: 'Télécommande', nav_updates: 'Mises à jour', nav_reset: 'Remise à zéro', quit: 'Quitter',
      gb: 'Go',
      sim_mode: 'Mode simulation : aucun OPPO branché, les réponses sont inventées.', sim_fresh: 'Départ : rien d\'installé', sim_ready: 'Départ : tout est prêt',
      home_sub: 'Tout ce qui compte pour le DAC, d\'un coup d\'œil.',
      patch_lost: 'ne tourne pas', patch_lost_d: 'Le patch était installé, mais il ne s’est pas lancé au démarrage de l’OPPO (vidinfo, qu’il lance, ne répond pas). Un autre module a sans doute pris sa place au démarrage (jb_overlay installé après lui, changement de région…) : réinstalle le patch, il gardera l’autre module.', reinstall: 'Réinstaller',
      c_oppo: 'OPPO', c_fw: 'Firmware', c_driver: 'Pilote', c_patch: 'Patch',
      online: 'en ligne', standby: 'en veille', unreachable: 'injoignable', not_found: 'à trouver', up_to_date: 'à jour', available: '%s dispo',
      oppo_fw: 'stéréo', absent: 'absent', missing: 'à installer', unknown: 'inconnu', ok: 'OK', problem: 'problème',
      oppo_none: 'pas encore trouvé', oppo_none_d: 'L\'assistant le cherche sur le réseau.', input: 'entrée %s', ssh_yes: 'SSH ouvert', ssh_no: 'pas de SSH',
      fw_none: 'DAC non branché', fw_none_d: 'Branche le port USB DAC de l\'OPPO sur ce PC.', fw_71: 'USB DAC 7.1, 8 canaux', fw_oppo: 'firmware d\'OPPO, stéréo', fw_factory: 'image d\'usine d\'OPPO (secours)',
      drv_none: 'pas installé', drv_none_d: 'Le pilote OPPO 3.34 est dans l\'assistant.', drv_d: 'Secure Boot : %s · format : %s', yes: 'oui', no: 'non',
      fmt_manual: 'manuel', fmt_auto: 'automatique', drv_code: 'code %s : le pilote ne démarre pas',
      patch_none: 'pas installé', patch_unknown: 'inconnu', patch_unknown_d: 'Il se signale à ce PC à chaque démarrage de l\'OPPO.', patch_d: 'canaux 3 à 8 : %s',
      sig_old: 'dernier connu, il y a %s', sig_title: 'Signal en ce moment', live: 'en direct', sig_usb: 'Le DAC reçoit (USB)', sig_dac: 'Le DAC', sig_out: 'L\'OPPO',
      sig_none: 'rien', sig_novid: 'vidinfo ne répond pas : il vient avec le patch du lecteur.', vol: 'volume %s', muted: 'muet', sound_on: 'son actif',
      q_test: 'Test des 8 canaux', q_test_d: 'Deux bips sur chaque enceinte, l\'une après l\'autre.', q_test_b: 'Lancer le test',
      q_fmt: 'Format du pilote', q_fmt_d: 'Le format que le pilote donne à Windows.', q_fmt_b: 'Changer',
      q_up: 'Mises à jour', q_up_none: 'Tout est à jour.', q_up_some: '%s à mettre à jour.', q_up_b: 'Voir',
      jb_title: 'Avant de commencer', jb_d: 'Ce qu’il faut pour un DAC USB 7.1 :',
      jb_need1: 'Un OPPO UDP-205 (le UDP-203 n’a pas de DAC USB).', jb_need2: 'Un lecteur jailbreaké, avec le firmware 65-0131 : sans lui, les canaux 3 à 8 restent muets.', jb_need3: 'Un PC Windows et un câble USB vers l’entrée USB DAC, à l’arrière de l’OPPO.',
      jb_q: 'Ton OPPO est-il jailbreaké ?', jb_yes: 'Oui, il est jailbreaké', jb_no: 'Pas encore',
      jb_why: 'Sans jailbreak, le nouveau firmware du DAC n’apporte rien : il reste en stéréo, comme aujourd’hui, et le MQA est perdu. L’assistant attend donc le jailbreak.',
      jb_ssh: 'Jailbreak détecté : le SSH de l’OPPO répond.', jb_said: 'Lecteur jailbreaké (ta réponse).', jb_change: 'Changer',
      jb_fw_warn: 'Firmware du lecteur : %s. Le patch demande le 65-0131 (jailbreaké).', jb_fw: 'firmware %s',
      un_title: 'Le lecteur : revenir au firmware d’OPPO', un_d: 'Annule le jailbreak : le firmware officiel d’OPPO de ta région revient sur le lecteur (paquet « Auto_ujb » de la communauté, par clé USB). Le patch du lecteur ne tourne plus ensuite : coche aussi « Remettre le firmware DAC d’OPPO (1.18) » ci-dessus pour retrouver le DAC stéréo avec MQA.',
      un_region: 'La région d’origine du lecteur', un_region_d: 'Celle de son firmware avant le jailbreak (un lecteur jailbreaké affiche toujours 20XRU). Une mauvaise région fait échouer le retour : le lecteur s’éteint et reste jailbreaké.', un_make: 'Préparer la clé de retour %s',
      un_steps: 'OPPO allumé et jailbreaké : éteins-le, branche la clé à l’arrière, rallume-le et ne touche plus à rien. Il redémarre deux fois de lui-même ; c’est fini quand il est revenu sur le firmware d’OPPO et que le tiroir s’ouvre. Puis : réglages d’usine.',
      un_read: 'Lire la clé %s', un_ok: 'Le lecteur est revenu au firmware officiel d’OPPO.', un_none: 'Pas encore de résultat sur cette clé.', un_fail: 'Le retour n’a pas été fait ; le journal ci-dessous dit pourquoi.', job_undo: 'Clé de retour',
      jk_title: 'Tout en une seule clé USB', jk_d: 'La sauvegarde du lecteur, le jailbreak (la méthode gratuite et automatique de la communauté : AVForums, « FREE Oppo and Clones Jailbreak », script de Liwil) et le patch du lecteur, d’un seul coup. L’application télécharge les fichiers de la communauté, non modifiés, et vérifie chacun ; le lecteur fait le reste tout seul, en redémarrant une fois de lui-même.',
      jk_post: 'Le fil, la méthode et ses fichiers', jk_open: 'Ouvrir',
      jk_p: 'Ton lecteur', jk_p_ok: 'OPPO %s : firmware %s, paquet %s.', jk_p_none: 'OPPO pas encore trouvé sur le réseau : choisis la région de ton firmware (Réglages › Device Setup › Firmware), ou cherche l’OPPO.', jk_find: 'Chercher l’OPPO',
      jk_p_unknown: 'Firmware %s : région non reconnue, choisis-la.', jk_p_old: 'Firmware %s : il faut d’abord le firmware officiel 65-0131 d’OPPO (par clé USB). Depuis 42-0329 ou plus ancien, passer d’abord par 45-0605.', jk_p_jb: 'Firmware %s : ce lecteur est peut-être déjà jailbreaké. Si oui, réponds « Oui » plus haut.',
      jk_p_standby: 'OPPO %s trouvé, en veille : allume-le pour que l’application lise sa version (et donc sa région).', jk_power: 'Allumer l’OPPO', jk_p_nofw: 'OPPO %s allumé, mais il ne donne pas encore sa version (il démarre ?) : attends quelques secondes, ou choisis la région.',
      jk_region: 'Région', jk_r_USA: 'USA (UDP20X)', jk_r_EU: 'Europe (UDP20XEU)', jk_r_RU: 'Russie (UDP20XRU)', jk_r_AU: 'Australie (UDP20XAU)', jk_r_EUBO: 'B&O Europe (EUBO)', jk_r_USBO: 'B&O USA (UDP20XBO-60-0625)',
      jk_1: '1. Préparer la clé', jk_1d: 'Une clé USB en FAT32 d’au moins 1 Go, branchée sur ce PC. Ses autres fichiers ne sont pas touchés.',
      jk_files: 'Dessus : la sauvegarde de la mémoire du lecteur (faite en premier, environ 515 Mo), le jailbreak (MAIN20XCN_RU.bin) et le firmware officiel de ta région (138 Mo chacun, téléchargés une seule fois), le patch du lecteur, et le script qui enchaîne tout.',
      jk_make: 'Préparer la clé %s', jk_no_fat: '%s est en %s : formate-la en FAT32 (clic droit › Formater ; une clé de 32 Go au plus).', jk_small: '%s : pas assez de place (1 Go libre).', jk_pick_region: 'Choisis d’abord la région.',
      jk_2: '2. Sur l’OPPO', jk_2d: 'Éteins-le. Branche la clé à l’arrière, aucune autre clé. Allume-le et ne touche plus à rien, pas même à la télécommande. D’abord la sauvegarde (environ 5 minutes), puis le jailbreak (l’afficheur : preparing… upgrading… rebooting) ; le lecteur redémarre seul et installe le patch. C’est fini quand le tiroir s’ouvre : environ 20 minutes.',
      jk_3: '3. De retour au PC', jk_3d: 'Rebranche la clé ici : l’application lit ce qui s’est passé et garde la sauvegarde du lecteur sur ce PC.', jk_read: 'Lire la clé %s',
      jk_res_none: 'Rien encore sur cette clé : elle n’est pas passée dans l’OPPO, ou pas jusqu’au bout.', jk_res_ok: 'Lecteur jailbreaké et patché.', jk_res_jb: 'Jailbreak fait ; le patch n’est pas encore installé (le lecteur a-t-il redémarré avec la clé ?).', jk_res_fail: 'Le jailbreak n’a pas été fait : le lecteur garde le firmware d’OPPO. Le journal ci-dessous dit pourquoi.',
      jk_backup: 'Sauvegarde du lecteur : %s fichiers, %s Mo, gardée dans %s',
      jk_4: '4. Les derniers réglages de l’OPPO', jk_4d: 'Réglages › Device Setup › Reset Factory Defaults. Si les menus passent en russe : bouton SETTINGS, 1re rubrique, 4e sous-rubrique, langue EN. Puis rallume le contrôle IP (Réglages › Réseau).', jk_done: 'C’est fait, la suite',
      jk_warn: 'Firmware non officiel, fait par la communauté : à tes risques. Ne lance jamais « Fmt Buda » ni « Fmt apda ».', job_jailbreak: 'Clé tout-en-un',
      e_stick_not_fat32: 'La clé n’est pas en FAT32.', e_stick_too_small: 'Pas assez de place sur la clé (1 Go libre).', e_no_such_drive: 'Cette clé n’est plus branchée.', e_unknown_region: 'Région inconnue.', e_jb_file_changed: 'Un fichier téléchargé n’est pas celui attendu : il n’a pas été mis sur la clé.', e_jb_file_missing: 'Un fichier manque dans le paquet du fil.', e_mega_error: 'MEGA refuse le téléchargement pour l’instant ; réessaie plus tard.',
      setup_sub: 'La première installation, pas à pas. Rien n\'est écrit dans le DAC sans ton accord.',
      st_oppo: 'OPPO', st_patch: 'Patch du lecteur', st_driver: 'Pilote', st_fw: 'Firmware DAC', st_test: 'Test des canaux',
      next: 'Suivant', back: 'Précédent', done_all: 'Tout est en place. Bonne écoute !',
      s1_title: 'Trouver l\'OPPO', s1_d: 'L\'OPPO doit être allumé (ou en veille), sur le même réseau que ce PC, avec le contrôle IP activé (Réglages › Réseau).',
      find: 'Chercher sur le réseau', finding: 'Recherche…', found_none: 'Aucun OPPO trouvé. Vérifie le contrôle IP, ou tape son adresse.', use: 'Utiliser', ip_ph: 'adresse IP, ex. 192.168.1.40',
      s1_ok: 'OPPO %s : contrôle IP actif.', telnet_found: '%s : un serveur Telnet répond sur le port 23. Si c\'est l\'OPPO, coupe Telnet sur l\'OPPO (option USE_TELNET de jb_overlay, ou celle de SuperSub) pour le contrôle IP.',
      s2_title: 'Patch du lecteur', s2_d: 'Il fait passer les canaux 3 à 8 sur l\'entrée USB DAC, et lance vidinfo (ce que reçoit le DAC). Il faut un OPPO jailbreaké.',
      s2_net: 'Par le réseau', s2_net_d: 'Le SSH de l\'OPPO est ouvert : installation directe, en une minute, sans clé USB.', s2_net_b: 'Installer par le réseau',
      s2_stick: 'Par une clé USB', s2_stick_d: 'Une clé en FAT32 : l\'application y prépare le dossier AutoScript.', s2_stick_b: 'Préparer la clé',
      s2_stick_steps: '1. Éteins l\'OPPO et branche la clé à l\'arrière.\n2. Débranche l\'OPPO du secteur, rebranche-le, allume-le.\n3. Attends que le tiroir s\'ouvre (une minute environ), puis rebranche la clé sur ce PC : le résultat s\'affiche ici.',
      s2_stick_wait: 'En attente du résultat sur la clé %s…', s2_no_drive: 'Aucune clé USB. Branche-en une sur ce PC.', s2_not_fat: 'La clé %s est en %s : il faut du FAT32.',
      s2_have: 'Patch %s installé.', s2_from: 'mises à jour depuis %s', s2_server_q: 'D\'où le patch prendra-t-il ses mises à jour ?',
      s2_server_d: 'Aujourd\'hui il les demande à %s (OPPO USB Music, sans doute). Ce PC est %s : il ne les sert que quand l\'application tourne.', s2_keep: 'Garder %s', s2_this_pc: 'Ce PC', s2_read: 'Lire sur l\'OPPO', s2_auth: 'Mot de passe root de l\'OPPO (s\'il n\'est ni vide ni celui par défaut)', save: 'Enregistrer',
      s3_title: 'Pilote OPPO', s3_d: 'Le pilote 3.34 d\'OPPO, signé par Microsoft, vient avec OPPO DAC 7.1 : son installateur le pose, sans le panneau ni les outils d\'OPPO (cette application fait leur travail). Il donne l\'ASIO et le DSD natif.',
      s3_b: 'Réinstaller le pilote', s3_started: 'L\'installateur d\'OPPO est lancé : suis ses fenêtres, puis reviens ici.', s3_have: 'Pilote %s installé.',
      s3_code52: 'Windows refuse le pilote (code 52, signature). Désinstalle l\'ancien pilote OPPO (Gestionnaire de périphériques), redémarre, puis installe celui-ci.',
      s3_generic: 'Le DAC utilise le pilote USB Audio de Windows : installe le pilote OPPO pour l\'ASIO, le DSD natif et la mise à jour du firmware.',
      s4_title: 'Firmware du DAC USB', s4_d: 'Le firmware USB DAC 7.1 donne 8 canaux au DAC. On peut revenir au firmware d\'OPPO quand on veut.',
      now: 'aujourd\'hui', after: 'après', s4_b: 'Écrire le firmware %s', s4_confirm: 'Écrire le firmware %s dans le DAC ?', s4_confirm_d: 'L\'application écrit le firmware elle-même, sans autre fenêtre (environ une minute). Ne débranche rien pendant l\'écriture.',
      s4_input: 'L\'OPPO est sur l\'entrée %s : le DAC USB n\'apparaît que sur l\'entrée USB DAC.', s4_to_usb: 'Passer sur USB DAC', s4_yes: 'Oui, écrire', cancel: 'Annuler', s4_safe: 'Si l\'écriture est interrompue, la puce repart sur l\'image d\'usine d\'OPPO, qui n\'est jamais effacée : on peut toujours recommencer.',
      s4_have: 'Le DAC a le firmware %s.', s4_need_dev: 'Branche le port USB DAC de l\'OPPO sur ce PC, OPPO allumé sur l\'entrée USB DAC.', s4_need_drv: 'Il faut d\'abord le pilote OPPO (étape 3).',
      s5_title: 'Test des 8 canaux', s5_d: 'Touche une enceinte : deux bips après 4 secondes (l\'OPPO coupe le son au début de chaque flux USB).',
      test_all: 'Tout tester', s5_hint: 'Si seules l\'avant gauche et l\'avant droite sonnent, le patch du lecteur ne tourne pas.', heard: 'Entendu', not_heard: 'Rien entendu',
      spk_fl: 'avant gauche', spk_fr: 'avant droite', spk_c: 'centre', spk_lfe: 'caisson', spk_sl: 'surround', spk_sr: 'surround', spk_bl: 'arrière', spk_br: 'arrière', you: 'toi',
      sound_sub: 'Le format que le pilote donne à Windows, et le test des enceintes.', fmt_name: '%s canaux, %s bits', fmt_set: 'Format : %s.', fmt_rate: 'Fréquence en cours : %s.', fmt_busy: 'Changer de format coupe le son un instant ; impossible pendant une lecture ASIO.',
      pn_title: 'Au démarrage de Windows', pn_ours: 'OPPO DAC 7.1 près de l\'horloge', pn_ours_d: 'L\'icône de l\'application dans la barre des tâches : format, fréquence, ouvrir. Sans fenêtre au démarrage.',
      pn_oppo_pkg: 'Le paquet d\'OPPO (pilote avec son panneau) est installé : l\'installateur d\'OPPO DAC 7.1 le remplace par le seul pilote.', e_driver_with_installer: 'Le pilote vient avec l\'installateur d\'OPPO DAC 7.1 (OPPO-DAC-7.1-Setup) : installe l\'application avec lui.', pn_oppo: 'Panneau OPPO', pn_oppo_on: 'Il démarre encore avec Windows (son icône près de l\'horloge). Cette application fait tout ce qu\'il fait.', pn_oppo_off: 'Remplacé par cette application : il ne démarre plus avec Windows.',
      pn_replace: 'Le remplacer', pn_restore: 'Le remettre', r_panel: 'Retirer OPPO DAC 7.1 du démarrage de Windows', r_panel_d: 'Plus d’icône près de l’horloge au démarrage ; l’application reste installée.', fmt_title: 'Format du pilote',
      fmt_m: 'Manuel', fmt_m_d: 'Le format choisi dans le panneau OPPO (onglet Format) reste : 8 canaux est recommandé.', fmt_a: 'Automatique', fmt_a_d: 'Le pilote choisit pour chaque morceau. JRiver se bloque quand il passe de 8 à 2 canaux.',
      recommended: 'recommandé', discouraged: 'déconseillé', fmt_panel: 'Ouvrir le panneau OPPO', fmt_formats: 'Les formats du panneau OPPO',
      fmt_8: '8 canaux : PCM stéréo, 5.1 et 7.1 jusqu\'à 192 kHz · DSD natif stéréo et 5.1 jusqu\'au DSD128', fmt_2: '2 canaux : PCM stéréo jusqu\'à 768 kHz · DSD natif stéréo jusqu\'au DSD512', fmt_6: '6 canaux, 24 bit : PCM 5.1 jusqu\'à 384 kHz · DSD natif 5.1 jusqu\'au DSD128',
      fmt_admin: 'Windows demande l\'autorisation d\'administrateur, puis le DAC redémarre (deux secondes de coupure).',
      signal_sub: 'Ce que le DAC reçoit vraiment, lu en direct sur l\'OPPO (vidinfo, port 8436).', sig_rate: 'Entrée USB', sig_mode: 'Mode du DAC', sig_vol: 'Volume du DAC', sig_src: 'Source du DAC', sig_hist: 'Les derniers changements', sig_hist_none: 'Rien encore.',
      sig_note: 'Pratique pour vérifier qu\'un lecteur ne rééchantillonne pas : ce que le morceau contient doit être ce que le DAC reçoit.',
      vol_fixed: 'Le volume de l\'OPPO ne bouge pas : il est réglé en volume fixe (Réglages de l\'OPPO › Audio). C\'est l\'ampli qui règle le volume.', oppo_sub: 'L\'OPPO par le réseau (contrôle IP), sans chercher sa télécommande.', volume: 'Volume', mute: 'Muet', power: 'Marche', power_off_b: 'Veille', power_d: 'marche / veille',
      in_usb: 'USB DAC', in_player: 'Lecteur', in_hdmi: 'HDMI', in_d: 'entrée', pure: 'Pure Audio', pure_d: 'vidéo coupée', oppo_about: 'L\'OPPO',
      ip_ok: 'contrôle IP sur le port 23', ssh_d: 'facultatif : installer le patch sans clé USB', telnet_note: 'Telnet actif sur l\'OPPO bloque le contrôle IP (même port).',
      updates_sub: 'Vérifiées sur GitHub. Rien ne s\'installe sans un clic.', u_app: 'Application OPPO DAC 7.1', u_fw: 'Firmware du DAC', u_patch: 'Patch du lecteur', u_driver: 'Pilote OPPO',
      u_installed: '%s installée · %s la dernière', u_dac: '%s sur le DAC · %s la dernière', u_patch_m: '%s sur l\'OPPO · %s le dernier', u_driver_m: '%s, la dernière version d\'OPPO',
      update: 'Mettre à jour', install: 'Installer', check_now: 'Vérifier maintenant', u_check: 'Vérifier chaque jour', u_check_d: 'et le signaler ici',
      fw_blocked: 'Le pare-feu de Windows bloque l\'OPPO : il ne pourra pas demander ses mises à jour.', fw_allow: 'Autoriser (réseau local seulement)', fw_ok: 'Le pare-feu laisse passer l\'OPPO.', u_serve: 'Servir le patch à l\'OPPO', u_serve_d: 'l\'OPPO demande les mises à jour du patch à ce PC à chaque démarrage (quand l\'application tourne)',
      reset_sub: 'Revenir à l\'OPPO d\'origine. Coche ce qu\'il faut défaire.', r_patch: 'Retirer le patch du lecteur', r_patch_d: 'Par le réseau (SSH), ou par une clé USB avec le fichier UNINSTALL. oppo-dv-mkv n\'est pas touché.',
      r_fw: 'Remettre le firmware DAC d\'OPPO (1.18)', r_fw_d: 'Stéréo, celui d\'origine. Fichiers d\'OPPO, inchangés.', r_fmt: 'Remettre le format du pilote en manuel', r_fmt_d: 'Le réglage par défaut du pilote.',
      r_drv: 'Désinstaller le pilote OPPO', r_drv_d: 'Seulement si tu n\'utilises plus le DAC USB depuis ce PC.', r_go: 'Remettre à zéro…', r_confirm: 'Tout remettre à zéro maintenant ?', r_yes: 'Oui, remettre à zéro',
      r_before: 'Avant de commencer', r_steps: '1. OPPO allumé, sur l\'entrée USB DAC, branché sur ce PC\n2. Retrait du patch (par le réseau)\n3. Firmware du DAC → 1.18\n4. Format manuel\n5. Démarrage de Windows, pilote (si cochés)',
      r_note: 'Le jailbreak et les autres mods de l\'OPPO (oppo-dv-mkv…) ne sont pas touchés ici. Pour annuler le jailbreak : la carte ci-dessous.', r_stick: 'Pas de SSH ? Préparer une clé de retrait',
      job_patch: 'Patch du lecteur', job_firmware: 'Firmware %s', job_reset: 'Remise à zéro', job_driver: 'Pilote', job_app_update: 'Mise à jour de l\'application',
      job_log: 'Journal détaillé (%s lignes)', job_done: 'Terminé.', job_failed: 'Échec : %s', job_click: 'Clique sur « Start » dans la fenêtre d\'OPPO (le bouton s\'active quand elle voit le DAC).', job_question: 'La fenêtre d\'OPPO pose une question, réponds-y : %s', job_ok: 'OK',
      e_no_oppo: 'Aucun OPPO choisi : l\'assistant le cherche.', e_no_ip_control: 'L\'OPPO ne répond pas au contrôle IP (port 23).', e_telnet: 'Telnet occupe le port 23 de l\'OPPO.',
      e_not_an_oppo: 'Ce n\'est pas un OPPO (pas de réponse à #QPW).', e_no_ssh: 'Pas de SSH sur l\'OPPO : passez par la clé USB, elle fait la même chose. (Le SSH vient d\'un mod facultatif, par exemple jb_overlay avec USE_SSH=1.)', e_oppo_auth: 'Mot de passe root refusé par l\'OPPO.',
      e_no_vidinfo: 'vidinfo ne répond pas (port 8436) : il vient avec le patch du lecteur.', e_no_device: 'Le DAC n\'est pas branché sur ce PC (ou l\'OPPO n\'est pas sur l\'entrée USB DAC).',
      e_no_oppo_driver: 'Le pilote OPPO n\'est pas installé.', e_flash_timeout: 'Le DAC n\'est pas revenu avec le nouveau firmware dans le temps prévu.', e_flash_failed: 'Le DAC a refusé l\'écriture : rien n\'est perdu, il garde ou retrouve un firmware qui démarre (au pire l\'image d\'usine d\'OPPO).', e_dfu_status: 'Le pilote OPPO a refusé une étape de la mise à jour.', e_several_devices: 'Plusieurs DAC OPPO sont branchés : n\'en garde qu\'un.', e_firmware_missing: 'Le firmware manque dans la release.', e_dfu_api_version: 'La version du pilote OPPO n\'est pas celle attendue (3.34).', e_not_allowed: 'Windows n\'a pas eu l\'autorisation d\'administrateur.',
      e_no_control_panel: 'Le panneau OPPO est introuvable (pilote absent ?).', e_no_oppo_output: 'Aucune sortie audio OPPO dans Windows.', e_not_8_channels: 'Le DAC n\'offre pas 8 canaux : firmware 7.1 et format 8 canaux nécessaires.',
      e_no_device_seen: 'Le DAC n\'a encore jamais été branché sur ce PC : branche-le une fois (OPPO sur l\'entrée USB DAC).', e_unexpected: 'Erreur inattendue', e_driver_timeout: 'Le pilote n\'est pas apparu dans Windows au bout de 5 minutes.', e_driver_installer_missing: 'L\'installateur du pilote manque dans la release.', e_bad_server: 'Adresse de serveur invalide.', e_busy: 'Une autre tâche est en cours.', e_no_release: 'GitHub ne répond pas : vérifie la connexion.', e_not_windows: 'Fonction réservée à Windows.', e_no_app_update: 'Pas de nouvelle version de l\'application.',
      e_not_installed: 'La mise à jour ne marche que dans l\'application installée (.exe).', e_oppo_off: 'L\'OPPO est en veille.', e_network: 'L\'application ne répond plus.',
      oppo_name: 'OPPO UDP-205'
    },
    en: {
      dv_title: 'Playback and buffers', dv_idle: 'Nothing playing', dv_streaming: 'Playing', dv_via: '%s through Windows, %s through ASIO',
      dv_usb: 'USB mode', dv_usb_d: 'The larger the buffer, the safer the playback (no clicks) and the longer the latency. For music, “Safe” or above costs nothing.',
      dv_asio_buf: 'ASIO buffer', dv_asio_d: 'For JRiver, foobar2000… through ASIO. Automatic nearly always suits.', dv_auto: 'Automatic', dv_samples: '%s samples', dv_min: 'Smallest at %s: %s samples.', dv_small: 'This ASIO buffer is below the smallest for this USB mode and rate: clicks are likely.',
      dv_buf_set: 'Set.', um_1: 'Minimum latency', um_2: 'Low latency', um_4: 'Standard', um_8: 'Relaxed', um_12: 'Reliable', um_16: 'Safe', um_32: 'Extra safe',
      dv_clock_bad: 'The DAC’s clock is not locked: the sound may drop. Unplug and plug the USB cable again.',
      dv_vol_low: 'The DAC’s volume is lowered or muted on: %s. That is not the DAC’s job (the amplifier sets the levels), and a muted channel is silent.', dv_all0: 'All back to 0 dB', dv_all0_ok: 'DAC volume back to 0 dB everywhere.', dv_asio_busy: 'ASIO is playing: the format cannot change.',
      dv_ch: 'front left|front right|centre|subwoofer|surround left|surround right|back left|back right', dv_master: 'overall',
      nav_home: 'Dashboard', nav_setup: 'Setup', nav_sound: 'Sound & channels', nav_signal: 'Signal',
      nav_oppo: 'Remote', nav_updates: 'Updates', nav_reset: 'Reset', quit: 'Quit',
      sim_mode: 'Simulation: no OPPO connected, the answers are made up.', sim_fresh: 'Start: nothing installed', sim_ready: 'Start: all set',
      home_sub: 'Everything that matters for the DAC, at a glance.',
      patch_lost: 'not running', patch_lost_d: 'The patch was installed, but it did not start with the OPPO (vidinfo, which it starts, does not answer). Another mod most likely took its place at start-up (jb_overlay installed after it, a region switch…): install the patch again, it keeps the other mod.', reinstall: 'Install again',
      c_oppo: 'OPPO', c_fw: 'Firmware', c_driver: 'Driver', c_patch: 'Patch',
      online: 'online', standby: 'standby', unreachable: 'unreachable', not_found: 'to find', up_to_date: 'up to date', available: '%s available',
      oppo_fw: 'stereo', absent: 'absent', missing: 'to install', unknown: 'unknown', ok: 'OK', problem: 'problem',
      oppo_none: 'not found yet', oppo_none_d: 'Setup looks for it on the network.', input: '%s input', ssh_yes: 'SSH open', ssh_no: 'no SSH',
      fw_none: 'DAC not connected', fw_none_d: 'Plug the OPPO\'s USB DAC port into this PC.', fw_71: 'USB DAC 7.1, 8 channels', fw_oppo: 'OPPO\'s firmware, stereo', fw_factory: 'OPPO\'s factory image (fallback)',
      drv_none: 'not installed', drv_none_d: 'OPPO\'s 3.34 driver is in Setup.', drv_d: 'Secure Boot: %s · format: %s', yes: 'yes', no: 'no',
      fmt_manual: 'manual', fmt_auto: 'automatic', drv_code: 'code %s: the driver does not start',
      patch_none: 'not installed', patch_unknown: 'unknown', patch_unknown_d: 'It reports to this PC at every start of the OPPO.', patch_d: 'channels 3-8: %s',
      sig_old: 'last known, %s ago', sig_title: 'Signal now', live: 'live', sig_usb: 'The DAC receives (USB)', sig_dac: 'The DAC', sig_out: 'The OPPO',
      sig_none: 'nothing', sig_novid: 'vidinfo does not answer: it comes with the player patch.', vol: 'volume %s', muted: 'muted', sound_on: 'sound on',
      q_test: 'Test of the 8 channels', q_test_d: 'Two beeps on each speaker, one after the other.', q_test_b: 'Start the test',
      q_fmt: 'Driver format', q_fmt_d: 'The format the driver gives Windows.', q_fmt_b: 'Change',
      q_up: 'Updates', q_up_none: 'Everything is up to date.', q_up_some: '%s to update.', q_up_b: 'See',
      jb_title: 'Before you start', jb_d: 'What a 7.1 USB DAC needs:',
      jb_need1: 'An OPPO UDP-205 (the UDP-203 has no USB DAC).', jb_need2: 'A jailbroken player on firmware 65-0131: without it, channels 3 to 8 stay silent.', jb_need3: 'A Windows PC and a USB cable to the USB DAC input, on the OPPO’s back.',
      jb_q: 'Is your OPPO jailbroken?', jb_yes: 'Yes, it is jailbroken', jb_no: 'Not yet',
      jb_why: 'Without the jailbreak the DAC’s new firmware brings nothing: it stays stereo, as today, and MQA is lost. So setup waits for the jailbreak.',
      jb_ssh: 'Jailbreak found: the OPPO’s SSH answers.', jb_said: 'Jailbroken player (your answer).', jb_change: 'Change',
      jb_fw_warn: 'Player firmware: %s. The patch needs 65-0131 (jailbroken).', jb_fw: 'firmware %s',
      un_title: 'The player: back to OPPO’s firmware', un_d: 'Undoes the jailbreak: OPPO’s own firmware of your region goes back on the player (the community’s “Auto_ujb” package, from a USB stick). The player patch no longer runs then: tick “Put OPPO’s DAC firmware back (1.18)” above too, for the stereo DAC with MQA.',
      un_region: 'The player’s own region', un_region_d: 'That of its firmware before the jailbreak (a jailbroken player always shows 20XRU). A wrong region makes it fail: the player switches off and stays jailbroken.', un_make: 'Prepare the way-back stick %s',
      un_steps: 'OPPO on and jailbroken: switch it off, plug the stick in at the back, switch it on and leave it alone. It restarts twice by itself; done when it is back on OPPO’s firmware and the tray opens. Then: factory reset.',
      un_read: 'Read stick %s', un_ok: 'The player is back on OPPO’s own firmware.', un_none: 'No result on this stick yet.', un_fail: 'The way back was not done; the log below says why.', job_undo: 'Way-back stick',
      jk_title: 'All on one USB stick', jk_d: 'The player’s backup, the jailbreak (the community’s free automatic method: AVForums, “FREE Oppo and Clones Jailbreak”, Liwil’s script) and the player patch, in one go. The app downloads the community’s files, unchanged, and checks each one; the player does the rest by itself, restarting once on its own.',
      jk_post: 'The thread, its method and files', jk_open: 'Open',
      jk_p: 'Your player', jk_p_ok: 'OPPO %s: firmware %s, package %s.', jk_p_none: 'OPPO not found on the network yet: pick your firmware’s region (Setup › Device Setup › Firmware), or look for the OPPO.', jk_find: 'Look for the OPPO',
      jk_p_unknown: 'Firmware %s: region not recognised, pick it.', jk_p_old: 'Firmware %s: OPPO’s official 65-0131 first (from a USB stick). From 42-0329 or older, 45-0605 first.', jk_p_jb: 'Firmware %s: this player may be jailbroken already. If so, answer “Yes” above.',
      jk_p_standby: 'OPPO %s found, in standby: switch it on for the app to read its version (and so its region).', jk_power: 'Switch the OPPO on', jk_p_nofw: 'OPPO %s on, but it does not give its version yet (starting?): wait a few seconds, or pick the region.',
      jk_region: 'Region', jk_r_USA: 'USA (UDP20X)', jk_r_EU: 'Europe (UDP20XEU)', jk_r_RU: 'Russia (UDP20XRU)', jk_r_AU: 'Australia (UDP20XAU)', jk_r_EUBO: 'B&O Europe (EUBO)', jk_r_USBO: 'B&O USA (UDP20XBO-60-0625)',
      jk_1: '1. Prepare the stick', jk_1d: 'A FAT32 USB stick with 1 GB free, plugged into this PC. Its other files are left alone.',
      jk_files: 'On it: the backup of the player’s memory (done first, about 515 MB), the jailbreak (MAIN20XCN_RU.bin) and OPPO’s firmware of your region (138 MB each, downloaded once), the player patch, and the script that chains them.',
      jk_make: 'Prepare stick %s', jk_no_fat: '%s is %s: format it FAT32 (right-click › Format; a stick of 32 GB at most).', jk_small: '%s: not enough room (1 GB free).', jk_pick_region: 'Pick the region first.',
      jk_2: '2. On the OPPO', jk_2d: 'Switch it off. Plug the stick in at the back, no other stick. Switch it on and leave it alone, the remote too. First the backup (about 5 minutes), then the jailbreak (the display: preparing… upgrading… rebooting); the player restarts by itself and installs the patch. Done when the tray opens: about 20 minutes.',
      jk_3: '3. Back at the PC', jk_3d: 'Plug the stick in here: the app reads what happened and keeps the player’s backup on this PC.', jk_read: 'Read stick %s',
      jk_res_none: 'Nothing on this stick yet: it has not been in the OPPO, or not to the end.', jk_res_ok: 'Player jailbroken and patched.', jk_res_jb: 'Jailbreak done; the patch is not installed yet (did the player restart with the stick in?).', jk_res_fail: 'The jailbreak was not done: the player keeps OPPO’s firmware. The log below says why.',
      jk_backup: 'Player backup: %s files, %s MB, kept in %s',
      jk_4: '4. The OPPO’s last settings', jk_4d: 'Setup › Device Setup › Reset Factory Defaults. If the menus turn Russian: SETTINGS button, 1st section, 4th subsection, language EN. Then turn IP control on again (Setup › Network).', jk_done: 'Done, next',
      jk_warn: 'Unofficial firmware, made by the community: at your own risk. Never run “Fmt Buda” or “Fmt apda”.', job_jailbreak: 'All-in-one stick',
      e_stick_not_fat32: 'The stick is not FAT32.', e_stick_too_small: 'Not enough room on the stick (1 GB free).', e_no_such_drive: 'This stick is no longer plugged in.', e_unknown_region: 'Unknown region.', e_jb_file_changed: 'A downloaded file is not the one expected: it was not put on the stick.', e_jb_file_missing: 'A file is missing from the thread’s package.', e_mega_error: 'MEGA refuses the download for now; try again later.',
      setup_sub: 'The first setup, step by step. Nothing is written to the DAC without your go.',
      st_oppo: 'OPPO', st_patch: 'Player patch', st_driver: 'Driver', st_fw: 'DAC firmware', st_test: 'Channel test',
      next: 'Next', back: 'Back', done_all: 'All set. Enjoy the music!',
      s1_title: 'Find the OPPO', s1_d: 'The OPPO on (or in standby), on the same network as this PC, with IP control on (Setup › Network).',
      find: 'Search the network', finding: 'Searching…', found_none: 'No OPPO found. Check its IP control, or type its address.', use: 'Use', ip_ph: 'IP address, e.g. 192.168.1.40',
      s1_ok: 'OPPO %s: IP control on.', telnet_found: '%s: a Telnet server answers on port 23. If it is the OPPO, turn Telnet off on the OPPO (jb_overlay\'s USE_TELNET, or SuperSub\'s option) for IP control.',
      s2_title: 'Player patch', s2_d: 'It passes channels 3-8 on the USB DAC input and starts vidinfo (what the DAC receives). Needs a jailbroken OPPO.',
      s2_net: 'Over the network', s2_net_d: 'The OPPO\'s SSH is open: installed directly, in a minute, no USB stick.', s2_net_b: 'Install over the network',
      s2_stick: 'With a USB stick', s2_stick_d: 'A FAT32 stick: the app writes the AutoScript folder to it.', s2_stick_b: 'Prepare the stick',
      s2_stick_steps: '1. Switch the OPPO off and plug the stick into its rear port.\n2. Unplug the OPPO from the mains, plug it back, switch it on.\n3. Wait for the tray to open (about a minute), then plug the stick back into this PC: the result shows here.',
      s2_stick_wait: 'Waiting for the result on stick %s…', s2_no_drive: 'No USB stick. Plug one into this PC.', s2_not_fat: 'Stick %s is %s: it must be FAT32.',
      s2_have: 'Patch %s installed.', s2_from: 'updates from %s', s2_server_q: 'Where should the patch get its updates?',
      s2_server_d: 'Today it asks %s (OPPO USB Music, most likely). This PC is %s: it serves them only while the app runs.', s2_keep: 'Keep %s', s2_this_pc: 'This PC', s2_read: 'Read it on the OPPO', s2_auth: 'The OPPO\'s root password (if neither empty nor the default one)', save: 'Save',
      s3_title: 'OPPO driver', s3_d: 'OPPO\'s 3.34 driver, signed by Microsoft, comes with OPPO DAC 7.1: its installer puts it in, without OPPO\'s panel and tools (this app does their work). It gives ASIO and native DSD.',
      s3_b: 'Install the driver again', s3_started: 'OPPO\'s installer is open: follow its windows, then come back here.', s3_have: 'Driver %s installed.',
      s3_code52: 'Windows refuses the driver (code 52, signature). Uninstall the old OPPO driver (Device Manager), restart, then install this one.',
      s3_generic: 'The DAC uses Windows\' USB Audio driver: install OPPO\'s for ASIO, native DSD and the firmware update.',
      s4_title: 'USB DAC firmware', s4_d: 'The USB DAC 7.1 firmware gives the DAC 8 channels. Going back to OPPO\'s is possible at any time.',
      now: 'now', after: 'after', s4_b: 'Write firmware %s', s4_confirm: 'Write firmware %s to the DAC?', s4_confirm_d: 'The app writes the firmware itself, no other window (about a minute). Unplug nothing while it writes.',
      s4_input: 'The OPPO is on its %s input: the USB DAC shows up on the USB DAC input only.', s4_to_usb: 'Switch to USB DAC', s4_yes: 'Yes, write it', cancel: 'Cancel', s4_safe: 'If writing stops halfway, the chip starts OPPO\'s factory image, never erased: you can always try again.',
      s4_have: 'The DAC has firmware %s.', s4_need_dev: 'Plug the OPPO\'s USB DAC port into this PC, the OPPO on its USB DAC input.', s4_need_drv: 'OPPO\'s driver first (step 3).',
      s5_title: 'Test of the 8 channels', s5_d: 'Touch a speaker: two beeps after 4 seconds (the OPPO mutes the start of every USB stream).',
      test_all: 'Test all', s5_hint: 'If only front left and right sound, the player patch is not running.', heard: 'Heard', not_heard: 'Heard nothing',
      spk_fl: 'front left', spk_fr: 'front right', spk_c: 'centre', spk_lfe: 'subwoofer', spk_sl: 'surround', spk_sr: 'surround', spk_bl: 'back', spk_br: 'back', you: 'you',
      sound_sub: 'The format the driver gives Windows, and the speaker test.', fmt_name: '%s channels, %s-bit', fmt_set: 'Format: %s.', fmt_rate: 'Sample rate now: %s.', fmt_busy: 'Changing the format cuts the sound a moment; not possible during ASIO playback.',
      pn_title: 'At Windows\' start', pn_ours: 'OPPO DAC 7.1 by the clock', pn_ours_d: 'The app\'s icon in the taskbar: format, sample rate, open. No window at start.',
      pn_oppo_pkg: 'OPPO\'s package (the driver with its panel) is installed: the OPPO DAC 7.1 installer replaces it with the driver alone.', e_driver_with_installer: 'The driver comes with the OPPO DAC 7.1 installer (OPPO-DAC-7.1-Setup): install the app with it.', pn_oppo: 'OPPO\'s panel', pn_oppo_on: 'It still starts with Windows (its icon by the clock). This app does all it does.', pn_oppo_off: 'Replaced by this app: it no longer starts with Windows.',
      pn_replace: 'Replace it', pn_restore: 'Put it back', r_panel: 'Take OPPO DAC 7.1 off Windows\' start', r_panel_d: 'No icon by the clock at start any more; the app stays installed.', fmt_title: 'Driver format',
      fmt_m: 'Manual', fmt_m_d: 'The format chosen in OPPO\'s control panel (Format tab) stays: 8 channels is recommended.', fmt_a: 'Automatic', fmt_a_d: 'The driver picks for each track. JRiver hangs when it goes from 8 to 2 channels.',
      recommended: 'recommended', discouraged: 'not recommended', fmt_panel: 'Open OPPO\'s control panel', fmt_formats: 'The formats of OPPO\'s panel',
      fmt_8: '8 channels: PCM stereo, 5.1 and 7.1 up to 192 kHz · native DSD stereo and 5.1 up to DSD128', fmt_2: '2 channels: PCM stereo up to 768 kHz · native DSD stereo up to DSD512', fmt_6: '6 channels, 24-bit: PCM 5.1 up to 384 kHz · native DSD 5.1 up to DSD128',
      fmt_admin: 'Windows asks for administrator rights, then the DAC restarts (two seconds of silence).',
      signal_sub: 'What the DAC really receives, read live on the OPPO (vidinfo, port 8436).', sig_rate: 'USB input', sig_mode: 'DAC mode', sig_vol: 'DAC volume', sig_src: 'DAC source', sig_hist: 'Latest changes', sig_hist_none: 'Nothing yet.',
      sig_note: 'Handy to check a player does not resample: what the track holds should be what the DAC receives.',
      vol_fixed: 'The OPPO\'s volume does not move: it is set to a fixed volume (the OPPO\'s Audio setup). The amplifier sets the volume.', oppo_sub: 'The OPPO over the network (IP control), no remote needed.', volume: 'Volume', mute: 'Mute', power: 'On', power_off_b: 'Standby', power_d: 'on / standby',
      in_usb: 'USB DAC', in_player: 'Player', in_hdmi: 'HDMI', in_d: 'input', pure: 'Pure Audio', pure_d: 'video off', oppo_about: 'The OPPO',
      ip_ok: 'IP control on port 23', ssh_d: 'optional: installs the patch without a USB stick', telnet_note: 'Telnet on the OPPO blocks IP control (same port).',
      updates_sub: 'Checked on GitHub. Nothing installs without a click.', u_app: 'OPPO DAC 7.1 app', u_fw: 'DAC firmware', u_patch: 'Player patch', u_driver: 'OPPO driver',
      u_installed: '%s installed · %s the latest', u_dac: '%s on the DAC · %s the latest', u_patch_m: '%s on the OPPO · %s the latest', u_driver_m: '%s, OPPO\'s latest',
      update: 'Update', install: 'Install', check_now: 'Check now', u_check: 'Check every day', u_check_d: 'and say so here',
      fw_blocked: 'Windows\' firewall blocks the OPPO: it cannot ask for its updates.', fw_allow: 'Allow (local network only)', fw_ok: 'The firewall lets the OPPO in.', u_serve: 'Serve the patch to the OPPO', u_serve_d: 'the OPPO asks this PC for patch updates at every start (while the app runs)',
      reset_sub: 'Back to the OPPO as it came. Tick what to undo.', r_patch: 'Remove the player patch', r_patch_d: 'Over the network (SSH), or with a USB stick holding UNINSTALL. oppo-dv-mkv is left alone.',
      r_fw: 'Put OPPO\'s DAC firmware back (1.18)', r_fw_d: 'Stereo, as it came. OPPO\'s own files, unchanged.', r_fmt: 'Driver format back to manual', r_fmt_d: 'The driver\'s default.',
      r_drv: 'Uninstall OPPO\'s driver', r_drv_d: 'Only if this PC no longer uses the USB DAC.', r_go: 'Reset…', r_confirm: 'Reset everything now?', r_yes: 'Yes, reset',
      r_before: 'Before you start', r_steps: '1. OPPO on, on its USB DAC input, plugged into this PC\n2. Patch removed (over the network)\n3. DAC firmware → 1.18\n4. Manual format\n5. Windows\' start, driver (if ticked)',
      r_note: 'The jailbreak and the OPPO\'s other mods (oppo-dv-mkv…) are not touched here. To undo the jailbreak: the card below.', r_stick: 'No SSH? Prepare a removal stick',
      job_patch: 'Player patch', job_firmware: 'Firmware %s', job_reset: 'Reset', job_driver: 'Driver', job_app_update: 'App update',
      job_log: 'Detailed log (%s lines)', job_done: 'Done.', job_failed: 'Failed: %s', job_click: 'Click "Start" in OPPO\'s window (it turns on once the tool sees the DAC).', job_question: 'OPPO\'s window asks something, answer it there: %s', job_ok: 'OK',
      e_no_oppo: 'No OPPO chosen: Setup looks for it.', e_no_ip_control: 'The OPPO does not answer IP control (port 23).', e_telnet: 'Telnet holds the OPPO\'s port 23.',
      e_not_an_oppo: 'Not an OPPO (no answer to #QPW).', e_no_ssh: 'No SSH on the OPPO: use the USB stick, it does the same. (SSH comes from an optional mod, jb_overlay with USE_SSH=1 for instance.)', e_oppo_auth: 'The OPPO refused the root password.',
      e_no_vidinfo: 'vidinfo does not answer (port 8436): it comes with the player patch.', e_no_device: 'The DAC is not plugged into this PC (or the OPPO is not on its USB DAC input).',
      e_no_oppo_driver: 'OPPO\'s driver is not installed.', e_flash_timeout: 'The DAC did not come back with the new firmware in time.', e_flash_failed: 'The DAC refused the write: nothing is lost, it keeps or gets back a firmware that starts (OPPO\'s factory image at worst).', e_dfu_status: 'OPPO\'s driver refused a step of the update.', e_several_devices: 'Several OPPO DACs are plugged in: keep one.', e_firmware_missing: 'The firmware is missing from the release.', e_dfu_api_version: 'OPPO\'s driver is not the expected version (3.34).', e_not_allowed: 'Windows was not given administrator rights.',
      e_no_control_panel: 'OPPO\'s control panel not found (driver missing?).', e_no_oppo_output: 'No OPPO audio output in Windows.', e_not_8_channels: 'The DAC offers no 8 channels: firmware 7.1 and the 8-channel format needed.',
      e_no_device_seen: 'The DAC was never plugged into this PC: plug it in once (the OPPO on its USB DAC input).', e_unexpected: 'Unexpected error', e_driver_timeout: 'The driver did not show up in Windows within 5 minutes.', e_driver_installer_missing: 'The driver installer is missing from the release.', e_bad_server: 'Invalid server address.', e_busy: 'Another task is running.', e_no_release: 'GitHub does not answer: check the connection.', e_not_windows: 'Windows only.', e_no_app_update: 'No new version of the app.',
      e_not_installed: 'Updating works in the installed app (.exe) only.', e_oppo_off: 'The OPPO is in standby.', e_network: 'The app no longer answers.',
      oppo_name: 'OPPO UDP-205', gb: 'GB'
    }
  };
  var LANG = 'fr';
  try { LANG = localStorage.getItem('oppodac.lang') || ((navigator.language || '').slice(0, 2) === 'fr' ? 'fr' : 'en'); } catch (e) { /* none */ }
  function t(k) {
    var s = (I18N[LANG] && I18N[LANG][k]) || I18N.en[k] || k, args = Array.prototype.slice.call(arguments, 1), i = 0;
    return s.replace(/%s/g, function () { var a = args[i++]; return a == null ? '' : String(a); });
  }
  function errText(code) {
    code = String(code || '');
    var base = code.split(':')[0];
    var text = I18N[LANG]['e_' + base] || I18N.en['e_' + base];
    return text ? text + (code.length > base.length ? ' (' + code.slice(base.length + 1).trim() + ')' : '') : code;
  }

  // ---------------------------------------------------------------------------------------------- helpers
  function el(tag, attrs, kids) {
    var n = document.createElement(tag);
    Object.keys(attrs || {}).forEach(function (k) {
      var v = attrs[k];
      if (v == null || v === false) return;
      if (k === 'text') n.textContent = v;
      else if (k === 'html') n.innerHTML = v;
      else if (k.slice(0, 2) === 'on') n.addEventListener(k.slice(2), v);
      else if (k === 'class') n.className = v;
      else n.setAttribute(k, v === true ? '' : v);
    });
    (kids || []).forEach(function (c) { if (c != null && c !== false) n.appendChild(typeof c === 'string' ? document.createTextNode(c) : c); });
    return n;
  }
  function api(path, body) {
    return fetch('/api/' + path, body === undefined ? {} : { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) })
      .then(function (r) { return r.json().catch(function () { return {}; }).then(function (j) { if (!r.ok) { var e = new Error(j.error || 'http_' + r.status); e.code = j.error; e.detail = j.detail; throw e; } return j; }); });
  }
  var toastTimer = null;
  function toast(text, ok) {
    var n = document.getElementById('toast');
    n.textContent = text; n.className = 'toast' + (ok ? ' ok' : ''); n.hidden = false;
    clearTimeout(toastTimer); toastTimer = setTimeout(function () { n.hidden = true; }, ok ? 5000 : 12000);
  }
  function fail(e) { toast(errText(e && (e.code || e.message)) + (e && e.detail ? ' (' + e.detail + ')' : '')); }
  function pill(kind, text) { return el('span', { class: 'pill ' + (kind || '') }, [el('i'), text]); }
  function newer(a, b) {
    var k = function (v) { var m = /^v?(\d+)\.(\d+)(?:\.(\d+))?/.exec(String(v || '')); return m ? [+m[1], +m[2], +(m[3] || 0)] : null; };
    var x = k(a), y = k(b); if (!x || !y) return false;
    for (var i = 0; i < 3; i++) if (x[i] !== y[i]) return x[i] > y[i];
    return false;
  }
  var INPUTS = { 0: 'in_player', 1: 'in_hdmi', 5: 'in_usb' };
  function inputName(o) { return INPUTS[o.input_id] ? t(INPUTS[o.input_id]) : (o.input || '?'); }
  function ago(s) { if (s == null) return '?'; s = Math.round(s); return s < 90 ? s + ' s' : s < 5400 ? Math.round(s / 60) + ' min' : Math.round(s / 3600) + ' h'; }
  function rateText(r) { if (!r) return '—'; return r >= 1e6 ? (r / 1e6).toFixed(1) + ' MHz' : (r % 1000 ? (r / 1000).toFixed(1) : r / 1000) + ' kHz'; }
  var ICON = {
    home: '<path d="M3 11l9-7 9 7v9a1 1 0 0 1-1 1h-5v-6H9v6H4a1 1 0 0 1-1-1z"/>',
    setup: '<path d="M4 6h16M4 12h10M4 18h6"/><circle cx="18" cy="16" r="3"/>',
    sound: '<rect x="6" y="3" width="12" height="18" rx="2"/><circle cx="12" cy="14" r="3.5"/><circle cx="12" cy="7" r="1"/>',
    signal: '<path d="M3 12h4l3-7 4 14 3-7h4"/>',
    oppo: '<rect x="7" y="2" width="10" height="20" rx="3"/><circle cx="12" cy="8" r="2"/><path d="M10 14h4M10 17h4"/>',
    updates: '<path d="M20 12a8 8 0 1 1-2.3-5.6M20 4v5h-5"/>',
    reset: '<path d="M4 12a8 8 0 1 0 2.3-5.6M4 4v5h5"/>',
    app: '<rect x="3" y="4" width="18" height="14" rx="2"/><path d="M8 21h8"/>',
    chip: '<rect x="5" y="5" width="14" height="14" rx="2"/><path d="M9 1v4M15 1v4M9 19v4M15 19v4M1 9h4M1 15h4M19 9h4M19 15h4"/>',
    patch: '<path d="M14 3l7 7-11 11H3v-7z"/>',
    driver: '<path d="M4 7h16M4 12h16M4 17h10"/>'
  };
  function icon(name) { return el('span', { html: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8">' + ICON[name] + '</svg>' }).firstChild; }

  // ---------------------------------------------------------------------------------------------- state
  var DRV = null, DRV_ERR = null, S = null, PAGE = 'home', STEP = null, SIG = null, SIG_ERR = null, HIST = [], FOUND = null, FINDING = false, DRIVES = null;
  var LOG_OPEN = true, CONFIRM = null, TESTED = {}, PLAYING = null, STICK = null, RESET = { patch: true, firmware: true, format: true, panel: true, driver: false };
  var PAGES = ['home', 'setup', 'sound', 'signal', 'oppo', 'updates', 'reset'];
  try { var h = location.hash.slice(1); if (PAGES.indexOf(h) >= 0) PAGE = h; } catch (e) { /* none */ }

  function fwLatest() { return (S && S.release && S.release.firmware) || '3.40'; }
  function stepDone(i) {
    if (!S) return false;
    var o = S.oppo || {}, d = S.device || {}, p = S.patch || {};
    if (i === 0) return !!(o.ip && o.power);
    if (i === 1) return !!p.version;
    if (i === 2) return !!S.driver && (!d.present || d.oppo_driver);
    if (i === 3) return !!(d.present && d.firmware === fwLatest());
    if (i === 4) return ['fl', 'fr', 'c', 'lfe', 'sl', 'sr', 'bl', 'br'].every(function (c) { return TESTED[c] === 'ok'; });
    return false;
  }
  function updatesCount() {
    if (!S) return 0;
    var r = S.release || {}, n = 0;
    if (r.app && newer(r.app, S.app.version)) n++;
    if (S.device && S.device.firmware && r.firmware && S.device.firmware !== r.firmware && /^3\./.test(S.device.firmware)) n++;
    if (S.patch && S.patch.version && r.patch && newer(r.patch, S.patch.version)) n++;
    return n;
  }

  var LOADED = null;          // the app's version this page came with: another one (an update) reloads the page
  function refresh() {
    return api('state').then(function (s) {
      if (LOADED && s.app && s.app.version !== LOADED) { location.reload(); return; }
      LOADED = LOADED || (s.app && s.app.version);
      S = s; render();
    }).catch(function () { /* the next poll */ });
  }
  function pollSignal() {
    if (!S || !(S.oppo || {}).ip || (PAGE !== 'home' && PAGE !== 'signal')) return;
    api('signal').then(function (x) {
      SIG = x; SIG_ERR = null;
      var key = x.format ? [x.format, x.dsd || rateText(x.rate)].join(' ') : null, last = HIST[0];
      if (key && (!last || last.key !== key)) HIST.unshift({ key: key, at: new Date() });
      HIST = HIST.slice(0, 12);
      if (!busyInput()) render();
    }).catch(function (e) { SIG = null; SIG_ERR = e.code || e.message; });
  }
  function busyInput() { var a = document.activeElement; return a && (a.tagName === 'INPUT' || a.tagName === 'SELECT') && document.getElementById('main').contains(a); }

  // ---------------------------------------------------------------------------------------------- shell
  function go(page) { PAGE = page; CONFIRM = null; try { history.replaceState(null, '', '#' + page); } catch (e) { /* none */ } render(); pollSignal(); pollDriver(); }

  function renderNav() {
    var nav = document.getElementById('nav');
    nav.textContent = '';
    nav.appendChild(el('div', { class: 'brand' }, [el('b', { text: 'OPPO DAC 7.1' }), el('span', { text: 'UDP-205 · USB DAC · ' + ((S && S.app.version) || '') })]));
    PAGES.forEach(function (p) {
      var a = el('a', { class: PAGE === p ? 'on' : '', onclick: function () { go(p); } }, [icon(p), t('nav_' + p)]);
      if (p === 'updates' && updatesCount()) a.appendChild(el('span', { class: 'dot' }));
      nav.appendChild(a);
    });
    nav.appendChild(el('div', { class: 'grow' }));
    if (S && S.simulated && !/[?&]shot\b/.test(location.search)) {
      var sel = el('select', { onchange: function () { api('sim', { scenario: sel.value }).then(function () { TESTED = {}; HIST = []; STEP = null; return refresh(); }); } },
        ['ready', 'fresh'].map(function (k) { var o = el('option', { value: k, text: t('sim_' + k) }); if (S.scenario === k) o.selected = true; return o; }));
      nav.appendChild(el('div', { class: 'sim' }, [t('sim_mode'), sel]));
    }
    nav.appendChild(el('div', { class: 'foot' }, [
      el('button', { class: LANG === 'fr' ? 'on' : '', text: 'FR', onclick: function () { setLang('fr'); } }),
      el('button', { class: LANG === 'en' ? 'on' : '', text: 'EN', onclick: function () { setLang('en'); } }),
      el('span', { class: 'sp' }),
      el('button', { text: t('quit'), onclick: function () { api('quit', {}).then(function () { window.close(); }); } })
    ]));
  }
  function setLang(l) { LANG = l; try { localStorage.setItem('oppodac.lang', l); } catch (e) { /* none */ } document.documentElement.lang = l; render(); }

  function render() {
    renderNav();
    if (busyInput()) return;
    var main = document.getElementById('main');
    var y = window.scrollY;
    main.textContent = '';
    if (!S) { main.appendChild(el('p', { class: 'sub' }, [el('span', { class: 'spin' }), ' …'])); return; }
    ({ home: pageHome, setup: pageSetup, sound: pageSound, signal: pageSignal, oppo: pageOppo, updates: pageUpdates, reset: pageReset })[PAGE](main);
    window.scrollTo(0, y);
  }
  function head(main, title, sub) { main.appendChild(el('h1', { text: title })); main.appendChild(el('p', { class: 'sub', text: sub })); }

  // ---------------------------------------------------------------------------------------------- job panel
  function jobPanel(kinds) {
    var j = S.job || {};
    if (!j.kind || kinds.indexOf(j.kind) < 0 || j.phase === 'idle') return null;
    var title = j.kind === 'firmware' ? t('job_firmware', j.target) : t('job_' + j.kind);
    var kids = [el('div', { class: 'row', style: 'margin-bottom:10px' }, [
      el('b', { text: title }), el('span', { class: 'sp' }),
      j.phase === 'done' ? pill('ok', t('job_done')) : j.phase === 'failed' ? pill('bad', t('problem')) : el('span', { class: 'spin' })])];
    if (j.progress != null && j.phase !== 'failed') {
      kids.push(el('div', { class: 'row', style: 'margin-bottom:6px' }, [el('span', { class: 'sp' }), el('span', { class: 'spec', text: Math.round(j.progress * 100) + ' %' + (j.progress_label && !/^(tool|writing|done|dfu)$/.test(j.progress_label) ? ' · ' + j.progress_label : '') })]));
      kids.push(el('div', { class: 'bar' }, [el('i', { style: 'width:' + Math.round(j.progress * 100) + '%' })]));
    }
    if (j.waiting === 'click_start') kids.push(el('p', { class: 'note warn', text: t('job_click') }));
    if (j.waiting === 'tool_question') kids.push(el('p', { class: 'note warn', text: t('job_question', (j.question || []).join(' — ')) }));
    if (j.progress != null && j.phase === 'running' && j.log && j.log.length) kids.push(el('div', { class: 'd', style: 'margin-top:6px', text: j.log[j.log.length - 1] }));
    if (j.log && j.log.length) {
      var box = el('div', { class: 'log', text: j.log.join('\n') });
      var det = el('details', { style: 'margin-top:12px', ontoggle: function () { LOG_OPEN = det.open; } }, [el('summary', { class: 'd', style: 'cursor:pointer', text: t('job_log', j.log.length) }), box]);
      det.open = LOG_OPEN;
      kids.push(det);
      setTimeout(function () { box.scrollTop = box.scrollHeight; }, 0);
    }
    if (j.phase === 'failed') kids.push(el('p', { class: 'note bad', text: t('job_failed', errText(j.error)) }));
    if (j.phase === 'done' || j.phase === 'failed') kids.push(el('div', { class: 'row', style: 'margin-top:12px' }, [el('span', { class: 'sp' }), el('button', { class: 'btn small', text: t('job_ok'), onclick: function () { api('job/clear', {}).then(refresh); } })]));
    return el('div', { class: 'card', style: 'margin-top:14px' }, kids);
  }
  function jobRunning() { var j = (S && S.job) || {}; return j.phase === 'running' || j.phase === 'waiting'; }

  // ---------------------------------------------------------------------------------------------- dashboard
  function cardOppo() {
    var o = S.oppo || {}, kids;
    if (!o.ip) return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_oppo'), el('span', { class: 'sp' }), pill('warn', t('not_found'))]), el('div', { class: 'v', text: t('oppo_none') }), el('div', { class: 'd', text: t('oppo_none_d') })]);
    var p = o.error ? pill('bad', t('unreachable')) : o.power === 'on' ? pill('ok', t('online')) : pill('', t('standby'));
    kids = [t('oppo_name') + (o.input ? ' · ' + t('input', inputName(o)) : ''), el('br'), o.ssh ? t('ssh_yes') : t('ssh_no')];
    return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_oppo'), el('span', { class: 'sp' }), p]), el('div', { class: 'v', text: o.ip }), el('div', { class: 'd' }, kids)]);
  }
  function fwInfo(v) { return v === fwLatest() || /^3\./.test(v || '') ? t('fw_71') : v === '1.12' ? t('fw_factory') : t('fw_oppo'); }
  function cardFw() {
    var d = S.device || {};
    if (!d.present) return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_fw'), el('span', { class: 'sp' }), pill('', t('absent'))]), el('div', { class: 'v', text: t('fw_none') }), el('div', { class: 'd', text: t('fw_none_d') })]);
    var latest = fwLatest(), p = d.firmware === latest ? pill('ok', t('up_to_date')) : /^3\./.test(d.firmware || '') ? pill('warn', t('available', latest)) : pill('warn', t('oppo_fw'));
    return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_fw'), el('span', { class: 'sp' }), p]), el('div', { class: 'v', text: d.firmware || '?' }), el('div', { class: 'd', text: fwInfo(d.firmware) })]);
  }
  function cardDriver() {
    var dr = S.driver, d = S.device || {};
    if (!dr) return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_driver'), el('span', { class: 'sp' }), pill('warn', t('missing'))]), el('div', { class: 'v', text: t('drv_none') }), el('div', { class: 'd', text: t('drv_none_d') })]);
    var prob = d.present && d.problem && d.problem !== 0;
    return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_driver'), el('span', { class: 'sp' }), prob ? pill('bad', t('problem')) : pill('ok', t('ok'))]),
      el('div', { class: 'v', text: 'OPPO ' + (dr.version || '?') }),
      el('div', { class: 'd', text: prob ? t('drv_code', d.problem) : t('drv_d', S.secure_boot == null ? '?' : S.secure_boot ? t('yes') : t('no'), t('fmt_' + (S.format_mode || 'manual'))) })]);
  }
  function patchLost() {          // installed, the OPPO on, but what it starts at every start-up is not there
    var o = S.oppo || {}, p = S.patch || {};
    return !!(p.version && o.power === 'on' && o.vidinfo === false && !p.dvmkv);
  }
  function cardPatch() {
    var p = S.patch || {}, latest = (S.release || {}).patch;
    if (patchLost()) return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_patch'), el('span', { class: 'sp' }), pill('bad', t('patch_lost'))]),
      el('div', { class: 'v', text: p.version }), el('div', { class: 'd', text: t('patch_lost_d') }),
      el('button', { class: 'btn small', style: 'margin-top:10px', text: t('reinstall'), onclick: function () { STEP = 1; go('setup'); } })]);
    if (!p.version) return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_patch'), el('span', { class: 'sp' }), pill('', t('unknown'))]), el('div', { class: 'v', text: t('patch_unknown') }), el('div', { class: 'd', text: t('patch_unknown_d') })]);
    var pp = latest && newer(latest, p.version) ? pill('warn', t('available', latest)) : pill('ok', t('up_to_date'));
    return el('div', { class: 'card' }, [el('div', { class: 'k' }, [t('c_patch'), el('span', { class: 'sp' }), pp]), el('div', { class: 'v', text: p.version }), el('div', { class: 'd', text: t('patch_d', p.mchfix || '?') })]);
  }
  function signalStrip() {
    var o = S.oppo || {}, node = function (title, big, small) { return el('div', { class: 'node' }, [el('div', { class: 't', text: title }), el('div', { class: 'b', text: big }), el('div', { class: 'spec', text: small || '' })]); };
    var stale = SIG && (o.power !== 'on' || (SIG.age != null && SIG.age > 120));
    var box = el('div', { class: 'card', style: 'margin-top:14px' }, [el('div', { class: 'row', style: 'margin-bottom:12px' }, [el('h2', { style: 'margin:0', text: t('sig_title') }), el('span', { class: 'sp' }),
      SIG ? (stale ? pill('', t('sig_old', ago(SIG.age))) : pill('ok', t('live'))) : null])]);
    if (!o.ip || !SIG) { box.appendChild(el('p', { class: 'd', text: !o.ip ? t('oppo_none_d') : t('sig_novid') })); return box; }
    var x = SIG;
    box.appendChild(el('div', { class: 'signal' }, [
      node(t('sig_usb'), x.format ? x.format + ' · ' + (x.dsd || rateText(x.rate)) : t('sig_none'), 'vidinfo /audio'),
      el('div', { class: 'arrow', text: '→' }),
      node(t('sig_dac'), x.dac_mode || '—', x.dac_source ? 'source : ' + x.dac_source : ''),
      el('div', { class: 'arrow', text: '→' }),
      node(t('sig_out'), o.input ? inputName(o) : '—', x.muted ? t('muted') : x.volume != null ? t('vol', x.volume) : t('sound_on'))]));
    return box;
  }
  function pageHome(main) {
    head(main, t('nav_home'), t('home_sub'));
    main.appendChild(el('div', { class: 'grid g4' }, [cardOppo(), cardFw(), cardDriver(), cardPatch()]));
    main.appendChild(signalStrip());
    var n = updatesCount();
    main.appendChild(el('div', { class: 'grid g3', style: 'margin-top:14px' }, [
      el('div', { class: 'card' }, [el('h2', { text: t('q_test') }), el('p', { class: 'd', style: 'margin:0 0 12px', text: t('q_test_d') }), el('button', { class: 'btn primary', text: t('q_test_b'), onclick: function () { go('sound'); } })]),
      el('div', { class: 'card' }, [el('h2', { text: t('q_fmt') }), el('p', { class: 'd', style: 'margin:0 0 12px', text: t('q_fmt_d') }), el('button', { class: 'btn', text: t('q_fmt_b'), onclick: function () { go('sound'); } })]),
      el('div', { class: 'card' }, [el('h2', { text: t('q_up') }), el('p', { class: 'd', style: 'margin:0 0 12px', text: n ? t('q_up_some', n) : t('q_up_none') }), el('button', { class: 'btn', text: t('q_up_b'), onclick: function () { go('updates'); } })])]));
  }

  // ---------------------------------------------------------------------------------------------- setup
  var JB_POST = 'https://www.avforums.com/threads/free-oppo-and-clones-jailbreak.2332399/';
  var JB_REGIONS = ['USA', 'EU', 'RU', 'AU', 'EUBO', 'USBO'], JB = { region: null, drive: null, res: null };
  function jbRegion(fw) {        // the player's firmware (#QVR) -> the package (jailbreak.py region_of)
    fw = String(fw || '').toUpperCase();
    if (!fw) return null;
    if (/EUBO/.test(fw)) return 'EUBO';
    if (/20XBO/.test(fw)) return 'USBO';
    if (/20XRU/.test(fw)) return 'RU';
    if (/20XEU/.test(fw)) return 'EU';
    if (/20XAU/.test(fw)) return 'AU';
    if (/20X-/.test(fw)) return 'USA';
    return null;
  }
  function jbKnown() { return !!((S.oppo || {}).ssh || (S.settings || {}).jailbreak === true); }
  function setJb(v) { return api('settings', { jailbreak: v }).then(function (s) { S = s; STEP = null; render(); }).catch(fail); }
  function jbGate() {
    var said = (S.settings || {}).jailbreak;
    var li = function (k) { return el('li', { style: 'margin:4px 0', text: t(k) }); };
    var gate = el('div', { class: 'card' }, [el('h2', { text: t('jb_title') }), el('p', { class: 'd', style: 'margin:0 0 6px', text: t('jb_d') }),
      el('ul', { style: 'margin:0 0 14px;padding-left:20px' }, [li('jb_need1'), li('jb_need2'), li('jb_need3')]),
      el('b', { text: t('jb_q') }),
      el('div', { class: 'row', style: 'margin-top:10px' }, [
        el('button', { class: 'btn primary', text: t('jb_yes'), onclick: function () { setJb(true); } }),
        el('button', { class: 'btn' + (said === false ? ' on' : ''), text: t('jb_no'), onclick: function () { setJb(false); } })]),
      el('p', { class: 'note warn', text: t('jb_why') })]);
    if (said !== false) return gate;
    return el('div', {}, [gate, jbStick()]);
  }
  function jbStick() {
    var o = S.oppo || {}, fw = o.firmware, auto = jbRegion(fw);
    if (!JB.region && auto) JB.region = auto;
    var big = function (n, title, kids) { return el('div', { class: 'item kv' }, [el('div', {}, [el('div', { class: 'n', text: title })].concat(kids)), null]); };
    var m = function (k) { var a = Array.prototype.slice.call(arguments); return el('div', { class: 'm', text: t.apply(null, a) }); };
    // the player
    var pk = [];
    if (o.ip && o.power === 'off') {
      pk.push(m('jk_p_standby', o.ip));
      pk.push(el('div', { style: 'margin-top:8px' }, [el('button', { class: 'btn small primary', text: t('jk_power'), onclick: function () { act('power_on'); } })]));
    } else if (o.ip && o.power === 'on' && !fw) {
      pk.push(m('jk_p_nofw', o.ip));
    } else if (o.ip && fw) {
      pk.push(m('jk_p_ok', o.ip, fw, auto ? t('jk_r_' + auto) : '?'));
      if (/20XRU/i.test(fw)) pk.push(el('p', { class: 'note warn', text: t('jk_p_jb', fw) }));
      else if (!/65-0131|60-0625/.test(fw)) pk.push(el('p', { class: 'note warn', text: t('jk_p_old', fw) }));
      if (!auto) pk.push(el('p', { class: 'note warn', text: t('jk_p_unknown', fw) }));
    } else {
      pk.push(m('jk_p_none'));
      pk.push(el('div', { style: 'margin-top:8px' }, [el('button', { class: 'btn small', disabled: FINDING, onclick: function () {
        FINDING = true; render();
        api('find', {}).then(function (r) { var f = (r.found || []).filter(function (x) { return x.kind === 'oppo'; })[0]; if (f) return api('select', { ip: f.ip }).then(refresh); toast(t('found_none')); })
          .catch(fail).then(function () { FINDING = false; render(); });
      } }, [FINDING ? el('span', { class: 'spin' }) : null, t('jk_find')])]));
    }
    var sel = el('select', { onchange: function () { JB.region = sel.value || null; render(); } },
      [el('option', { value: '', text: '—' })].concat(JB_REGIONS.map(function (r) { var op = el('option', { value: r, text: t('jk_r_' + r) }); if (JB.region === r) op.selected = true; return op; })));
    pk.push(el('div', { class: 'row', style: 'margin-top:8px' }, [el('span', { class: 'd', style: 'margin:0', text: t('jk_region') }), sel]));
    // the stick
    var sk = [m('jk_1d'), m('jk_files')];
    if (DRIVES == null) { api('drives').then(function (d) { DRIVES = d; render(); }).catch(function () { DRIVES = []; }); sk.push(el('span', { class: 'spin' })); }
    else {
      if (!DRIVES.length) sk.push(el('p', { class: 'note warn', text: t('s2_no_drive') }));
      DRIVES.forEach(function (d) {
        var fat = /FAT32/i.test(d.fs || ''), room = (d.free || 0) >= 9e8, ok = fat && room;
        sk.push(el('div', { class: 'item' }, [el('div', { class: 'ic', text: d.drive.slice(0, 2) }),
          el('div', {}, [el('div', { class: 'n', text: (d.label || 'USB') + ' (' + d.drive + ')' }),
            el('div', { class: 'm', text: !fat ? t('jk_no_fat', d.drive, d.fs || '?') : !room ? t('jk_small', d.drive) : d.fs + ' · ' + Math.round((d.size || 0) / 1e9) + ' ' + t('gb') })]),
          el('button', { class: 'btn small' + (ok ? ' primary' : ''), disabled: !ok || jobRunning(), text: t('jk_make', d.drive.slice(0, 2)), onclick: function () {
            if (!JB.region) { toast(t('jk_pick_region')); return; }
            JB.drive = d.drive; JB.res = null;
            api('jailbreak/stick', { drive: d.drive, region: JB.region }).then(refresh).catch(fail);
          } })]));
      });
      sk.push(el('div', { class: 'row', style: 'margin-top:8px' }, [el('button', { class: 'btn small', text: '↻', onclick: function () { DRIVES = null; render(); } })]));
    }
    var jp = jobPanel(['jailbreak']);
    if (jp) sk.push(jp);
    // back at the PC
    var rk = [m('jk_3d')], drive = JB.drive || (DRIVES && DRIVES[0] && DRIVES[0].drive);
    if (drive) rk.push(el('div', { style: 'margin-top:8px' }, [el('button', { class: 'btn small', text: t('jk_read', drive.slice(0, 2)), onclick: function () {
      api('jailbreak/stick?drive=' + encodeURIComponent(drive)).then(function (r) { JB.res = r; render(); }).catch(fail);
    } })]));
    var r = JB.res;
    if (r) {
      if (!r.setup && !r.jailbreak) rk.push(el('p', { class: 'note warn', text: t('jk_res_none') }));
      else rk.push(el('p', { class: 'note ' + (r.done && r.patched ? '' : r.jailbroken ? 'warn' : 'bad'), text: r.done && r.patched ? t('jk_res_ok') : r.jailbroken ? t('jk_res_jb') : t('jk_res_fail') }));
      if (r.backup) rk.push(m('jk_backup', r.backup.files, Math.round(r.backup.size / 1e6), r.backup.kept));
      if (r.setup || r.jailbreak) rk.push(el('div', { class: 'log', style: 'margin-top:8px', text: [r.setup, r.jailbreak, r.patch].filter(Boolean).join('\n\n') }));
    }
    var link = el('a', { class: 'btn small', href: JB_POST, target: '_blank', rel: 'noopener', style: 'text-decoration:none', text: t('jk_post') + ' ↗' });
    var card = el('div', { class: 'card', style: 'margin-top:14px' }, [el('div', { class: 'row', style: 'margin-bottom:6px' }, [el('h2', { style: 'margin:0', text: t('jk_title') }), el('span', { class: 'sp' }), link]),
      el('p', { class: 'd', style: 'margin:0 0 4px', text: t('jk_d') }),
      big(0, t('jk_p'), pk), big(1, t('jk_1'), sk), big(2, t('jk_2'), [m('jk_2d')]), big(3, t('jk_3'), rk),
      big(4, t('jk_4'), [m('jk_4d'), el('div', { style: 'margin-top:8px' }, [el('button', { class: 'btn primary', text: t('jk_done'), onclick: function () { setJb(true); } })])])]);
    return el('div', {}, [card,
      el('p', { class: 'note bad', text: t('jk_warn') })]);
  }
  function pageSetup(main) {
    head(main, t('nav_setup'), t('setup_sub'));
    if (!jbKnown()) { main.appendChild(jbGate()); return; }
    var names = ['st_oppo', 'st_patch', 'st_driver', 'st_fw', 'st_test'];
    if (STEP == null) { STEP = 0; while (STEP < 4 && stepDone(STEP)) STEP++; }
    main.appendChild(el('div', { class: 'steps' }, names.map(function (n, i) {
      return el('a', { class: i === STEP ? 'cur' : stepDone(i) ? 'done' : '', onclick: function () { STEP = i; CONFIRM = null; render(); } }, [(i + 1) + ' · ' + t(n)]);
    })));
    var body = [stepOppo, stepPatch, stepDriver, stepFirmware, stepTest][STEP]();
    main.appendChild(body);
    main.appendChild(el('div', { class: 'row', style: 'margin-top:14px' }, [
      STEP > 0 ? el('button', { class: 'btn', text: t('back'), onclick: function () { STEP--; CONFIRM = null; render(); } }) : null,
      el('span', { class: 'sp' }),
      STEP < 4 ? el('button', { class: 'btn' + (stepDone(STEP) ? ' primary' : ''), text: t('next'), onclick: function () { STEP++; CONFIRM = null; render(); } }) : (stepDone(4) ? el('span', { class: 'pill ok', text: t('done_all') }) : null)]));
  }
  function stepCard(title, desc, kids) { return el('div', { class: 'card' }, [el('h2', { text: title }), el('p', { class: 'd', style: 'margin:0 0 14px', text: desc })].concat(kids)); }

  function stepOppo() {
    var o = S.oppo || {}, kids = [];
    if (o.ip && o.power) kids.push(el('p', { class: 'note', text: t('s1_ok', o.ip) + (o.firmware ? ' · ' + t('jb_fw', o.firmware) : '') }));
    if (o.firmware && !/65-0131/.test(o.firmware)) kids.push(el('p', { class: 'note warn', text: t('jb_fw_warn', o.firmware) }));
    kids.push(el('div', { class: 'row', style: 'margin:0 0 12px' }, [o.ssh ? pill('ok', t('jb_ssh')) : pill('ok', t('jb_said')),
      o.ssh ? null : el('button', { class: 'btn small', text: t('jb_change'), onclick: function () { setJb(null); } })]));
    var ipIn = el('input', { type: 'text', placeholder: t('ip_ph'), value: o.ip || '' });
    kids.push(el('div', { class: 'row' }, [
      el('button', { class: 'btn primary', disabled: FINDING, onclick: function () {
        FINDING = true; FOUND = null; render();
        api('find', {}).then(function (r) { FOUND = r.found; }).catch(fail).then(function () { FINDING = false; render(); });
      } }, [FINDING ? el('span', { class: 'spin' }) : null, FINDING ? t('finding') : t('find')]),
      ipIn, el('button', { class: 'btn', text: t('use'), onclick: function () { choose(ipIn.value.trim()); } })]));
    if (FOUND) {
      if (!FOUND.length) kids.push(el('p', { class: 'note warn', text: t('found_none') }));
      kids.push(el('div', { class: 'list', style: 'margin-top:10px' }, FOUND.slice().sort(function (a, b) { return (a.kind === 'oppo' ? 0 : 1) - (b.kind === 'oppo' ? 0 : 1); }).map(function (f) {
        if (f.kind === 'telnet') return el('div', { class: 'item' }, [el('div', { class: 'ic', text: '23' }), el('div', {}, [el('div', { class: 'n', text: f.ip }), el('div', { class: 'm', text: t('telnet_found', f.ip) })]), null]);
        return el('div', { class: 'item', onclick: function () { choose(f.ip); } }, [el('div', { class: 'ic', text: 'ip' }), el('div', {}, [el('div', { class: 'n', text: t('oppo_name') + ' · ' + f.ip }), el('div', { class: 'm', text: f.power === 'on' ? t('online') : t('standby') })]), el('button', { class: 'btn small primary', text: t('use') })]);
      })));
    }
    return stepCard(t('s1_title'), t('s1_d'), kids);
  }
  function choose(ip) { if (!ip) return; api('select', { ip: ip }).then(function () { FOUND = null; return refresh(); }).then(function () { toast(t('s1_ok', ip), true); }).catch(fail); }

  function stepPatch() {
    var o = S.oppo || {}, p = S.patch || {}, kids = [];
    if (patchLost()) kids.push(el('p', { class: 'note bad', text: t('patch_lost_d') }));
    else if (p.version) kids.push(el('p', { class: 'note', text: t('s2_have', p.version) + ' · ' + t('patch_d', p.mchfix || '?') + (p.server ? ' · ' + t('s2_from', p.server) : '') + (p.dvmkv ? ' · oppo-dv-mkv' : '') }));
    var net = el('div', { class: 'card' }, [el('h2', { text: t('s2_net') }), el('p', { class: 'd', style: 'margin:0 0 12px', text: t('s2_net_d') }),
      el('div', { class: 'row' }, [
        el('button', { class: 'btn primary', disabled: !o.ip || !o.ssh || jobRunning(), text: t('s2_net_b'), onclick: function () {
          if (p.server && p.server !== p.this_pc) { CONFIRM = 'patch'; render(); } else api('patch/network', {}).then(refresh).catch(fail);
        } }),
        o.ip && o.ssh ? el('button', { class: 'btn', text: t('s2_read'), onclick: function () { api('patch/ssh').then(function (r) { toast('patch: ' + (r.version || '—') + ' · mchfix: ' + (r.mchfix || '—'), true); }).catch(fail); } }) : null]),
      !o.ssh && o.ip ? el('p', { class: 'note warn', text: errText('no_ssh') }) : null,
      CONFIRM === 'patch' ? el('div', { class: 'card', style: 'margin-top:12px;border-color:var(--accent)' }, [el('b', { text: t('s2_server_q') }), el('p', { class: 'd', text: t('s2_server_d', p.server, p.this_pc || '—') }),
        el('div', { class: 'row', style: 'margin-top:8px' }, [el('button', { class: 'btn small primary', text: t('s2_keep', p.server), onclick: function () { CONFIRM = null; api('patch/network', { server: p.server }).then(refresh).catch(fail); } }),
          el('button', { class: 'btn small', disabled: !p.this_pc, text: t('s2_this_pc'), onclick: function () { CONFIRM = null; api('patch/network', {}).then(refresh).catch(fail); } }),
          el('button', { class: 'btn small', text: t('cancel'), onclick: function () { CONFIRM = null; render(); } })])]) : null,
      passwordRow()]);
    var stick = el('div', { class: 'card' }, [el('h2', { text: t('s2_stick') }), el('p', { class: 'd', style: 'margin:0 0 12px', text: t('s2_stick_d') }), stickBox(false)]);
    kids.push(el('div', { class: 'grid g2' }, [net, stick]));
    var jp = jobPanel(['patch']);
    if (jp) kids.push(jp);
    return stepCard(t('s2_title'), t('s2_d'), kids);
  }
  function passwordRow() {
    var pw = el('input', { type: 'password', placeholder: '••••' });
    return el('details', { style: 'margin-top:12px' }, [el('summary', { class: 'd', style: 'cursor:pointer', text: t('s2_auth') }),
      el('div', { class: 'row', style: 'margin-top:8px' }, [pw, el('button', { class: 'btn small', text: t('save'), onclick: function () { api('settings', { oppo_password: pw.value }).then(function () { toast(t('save') + ' ✓', true); }).catch(fail); } })])]);
  }
  function stickBox(uninstall) {
    var box = el('div', {});
    if (DRIVES == null) { api('drives').then(function (d) { DRIVES = d; render(); }).catch(function () { DRIVES = []; }); box.appendChild(el('span', { class: 'spin' })); return box; }
    if (!DRIVES.length) box.appendChild(el('p', { class: 'note warn', text: t('s2_no_drive') }));
    DRIVES.forEach(function (d) {
      var fat = /FAT32/i.test(d.fs || '');
      box.appendChild(el('div', { class: 'item' }, [el('div', { class: 'ic', text: d.drive.slice(0, 2) }),
        el('div', {}, [el('div', { class: 'n', text: (d.label || 'USB') + ' (' + d.drive + ')' }), el('div', { class: 'm', text: fat ? (d.fs + ' · ' + Math.round((d.size || 0) / 1e9) + ' ' + t('gb')) : t('s2_not_fat', d.drive, d.fs || '?') })]),
        el('button', { class: 'btn small' + (fat ? ' primary' : ''), disabled: !fat, text: t('s2_stick_b'), onclick: function () {
          api('patch/stick', { drive: d.drive, uninstall: uninstall }).then(function () { STICK = { drive: d.drive, since: Date.now() }; render(); }).catch(fail);
        } })]));
    });
    box.appendChild(el('div', { class: 'row', style: 'margin-top:8px' }, [el('button', { class: 'btn small', text: '↻', onclick: function () { DRIVES = null; render(); } })]));
    if (STICK) {
      box.appendChild(el('div', { class: 'log', style: 'margin-top:10px', text: t('s2_stick_steps') }));
      box.appendChild(el('p', { class: 'note' }, [el('span', { class: 'spin' }), ' ', t('s2_stick_wait', STICK.drive)]));
    }
    return box;
  }
  function pollStick() {
    if (!STICK) return;
    api('patch/stick?drive=' + encodeURIComponent(STICK.drive)).then(function (r) {
      if (r.result) { toast(r.result, /INSTALLED|REMOVED/.test(r.result)); STICK = null; refresh(); }
    }).catch(function () { /* stick not there */ });
  }

  function stepDriver() {
    var dr = S.driver, d = S.device || {}, kids = [];
    if (dr) kids.push(el('p', { class: 'note', text: t('s3_have', dr.version || '?') }));
    if (d.present && d.problem === 52) kids.push(el('p', { class: 'note bad', text: t('s3_code52') }));
    else if (d.present && !d.oppo_driver) kids.push(el('p', { class: 'note warn', text: t('s3_generic') }));
    kids.push(el('div', { class: 'row' }, [el('button', { class: 'btn' + (dr ? '' : ' primary'), disabled: jobRunning(), text: t('s3_b'), onclick: function () {
      api('driver/install', {}).then(refresh).catch(fail);
    } })]));
    var jp = jobPanel(['driver']);
    if (jp) kids.push(jp);
    return stepCard(t('s3_title'), t('s3_d'), kids);
  }

  function firmwareBox(target) {
    var d = S.device || {}, kids = [];
    kids.push(el('div', { class: 'fw' }, [
      el('div', { class: 'box' }, [el('div', { class: 'spec', text: t('now') }), el('div', { class: 'n', text: d.present ? (d.firmware || '?') : '—' }), el('div', { class: 'd', text: d.present ? fwInfo(d.firmware) : t('fw_none') })]),
      el('div', { class: 'arrow', text: '→' }),
      el('div', { class: 'box to' }, [el('div', { class: 'spec', text: t('after') }), el('div', { class: 'n', text: target }), el('div', { class: 'd', text: fwInfo(target) })])]));
    var o = S.oppo || {};
    if (o.ip && o.power === 'on' && o.input_id != null && o.input_id !== 5) {
      kids.push(el('div', { class: 'note warn' }, [t('s4_input', inputName(o)), ' ', el('button', { class: 'btn small', text: t('s4_to_usb'), onclick: function () { act('usb_dac'); } })]));
    }
    if (!d.present) kids.push(el('p', { class: 'note warn', text: t('s4_need_dev') }));
    else if (!d.oppo_driver) kids.push(el('p', { class: 'note warn', text: t('s4_need_drv') }));
    else if (d.firmware === target) kids.push(el('p', { class: 'note', text: t('s4_have', target) }));
    var can = d.present && d.oppo_driver && d.firmware !== target && !jobRunning();
    if (CONFIRM === 'flash:' + target) {
      kids.push(el('div', { class: 'card', style: 'margin-top:14px;border-color:var(--accent)' }, [el('b', { text: t('s4_confirm', target) }), el('p', { class: 'd', text: t('s4_confirm_d') }),
        el('div', { class: 'row', style: 'margin-top:10px' }, [el('span', { class: 'sp' }), el('button', { class: 'btn', text: t('cancel'), onclick: function () { CONFIRM = null; render(); } }),
          el('button', { class: 'btn primary', text: t('s4_yes'), onclick: function () { CONFIRM = null; api('firmware', { target: target }).then(refresh).catch(fail); } })])]));
    } else {
      kids.push(el('div', { class: 'row', style: 'margin-top:14px' }, [el('button', { class: 'btn primary', disabled: !can, text: t('s4_b', target), onclick: function () { CONFIRM = 'flash:' + target; render(); } })]));
    }
    kids.push(el('p', { class: 'note', text: t('s4_safe') }));
    var jp = jobPanel(['firmware']);
    if (jp) kids.push(jp);
    return kids;
  }
  function stepFirmware() { return stepCard(t('s4_title'), t('s4_d'), firmwareBox(fwLatest())); }

  var SPK = [['fl', 22, 16, 'AVG', 'FL'], ['c', 50, 12, 'C', 'C'], ['fr', 78, 16, 'AVD', 'FR'], ['lfe', 50, 38, 'LFE', 'LFE'], ['sl', 9, 55, 'SG', 'SL'], ['sr', 91, 55, 'SD', 'SR'], ['bl', 28, 88, 'ARG', 'BL'], ['br', 72, 88, 'ARD', 'BR']];
  function room() {
    var r = el('div', { class: 'room' });
    SPK.forEach(function (s) {
      var st = TESTED[s[0]];
      r.appendChild(el('div', { class: 'spk' + (PLAYING === s[0] ? ' play' : st === 'ok' ? ' ok' : ''), style: 'left:' + s[1] + '%;top:' + s[2] + '%' + (s[0] === 'lfe' ? ';width:56px;margin-left:-28px' : ''),
        onclick: function () { testOne(s[0]); } }, [LANG === 'fr' ? s[3] : s[4], el('small', { text: PLAYING === s[0] ? '♪ …' : t('spk_' + s[0]) })]));
    });
    r.appendChild(el('div', { class: 'seat', html: '●<br>' + t('you') }));
    return r;
  }
  function testOne(ch) {
    if (PLAYING) return Promise.resolve();
    PLAYING = ch; render();
    return api('test', { channel: ch }).then(function () { TESTED[ch] = 'ok'; }).catch(function (e) { TESTED[ch] = 'err'; fail(e); throw e; }).then(function () { PLAYING = null; render(); }, function (e) { PLAYING = null; render(); throw e; });
  }
  function testAll() {
    var chain = Promise.resolve();
    SPK.forEach(function (s) { chain = chain.then(function () { return testOne(s[0]); }); });
    chain.catch(function () { /* stopped at the first error */ });
  }
  function testCard() {
    return el('div', { class: 'card' }, [el('div', { class: 'row', style: 'margin-bottom:12px' }, [el('h2', { style: 'margin:0', text: t('s5_title') }), el('span', { class: 'sp' }), el('button', { class: 'btn small', disabled: !!PLAYING, text: t('test_all'), onclick: testAll })]),
      room(), el('p', { class: 'd', text: t('s5_d') + ' ' + t('s5_hint') })]);
  }
  function stepTest() { return testCard(); }

  // ---------------------------------------------------------------------------------------------- sound
  function pageSound(main) {
    head(main, t('nav_sound'), t('sound_sub'));
    var st = S.stream, mode = S.format_mode || 'manual';
    var kids = [el('h2', { text: t('fmt_title') })];
    if (!S.driver) kids.push(el('p', { class: 'note warn', text: t('drv_none_d') }));
    else if (!st || st.error || !st.formats) kids.push(el('p', { class: 'note warn', text: st && st.error ? errText(st.error) : t('s4_need_dev') }));
    else {
      var desc = { 8: t('fmt_8'), 2: t('fmt_2'), 6: t('fmt_6') };
      st.formats.forEach(function (f) {
        kids.push(el('div', { class: 'opt' + (st.current === f.id ? ' on' : ''), onclick: function () {
          if (st.current === f.id) return;
          api('stream', { id: f.id }).then(function () { toast(t('fmt_set', t('fmt_name', f.channels, f.bits)), true); return refresh(); }).catch(fail);
        } }, [el('div', { class: 'radio' }), el('div', {}, [el('b', { text: t('fmt_name', f.channels, f.bits) }), ' ', f.channels === 8 ? el('span', { class: 'pill ok', text: t('recommended') }) : null,
          el('p', { text: (desc[f.channels] || '').replace(/^[^:]*:\s*/, '') })])]));
      });
      kids.push(el('p', { class: 'note', text: t('fmt_rate', st.rate ? rateText(st.rate) : '—') + ' ' + t('fmt_busy') }));
      kids.push(el('div', { class: 'row', style: 'margin-top:12px' }, [el('div', { style: 'flex:1;min-width:0' }, [el('b', { text: t('fmt_a') }), ' ', el('span', { class: 'pill warn', text: t('discouraged') }), el('div', { class: 'd', text: t('fmt_a_d') })]),
        el('button', { class: 'toggle' + (mode === 'auto' ? ' on' : ''), onclick: function () { toast(t('fmt_admin'), true); api('format', { mode: mode === 'auto' ? 'manual' : 'auto' }).then(refresh).catch(fail); } })]));
    }
    var p = S.panel || {};
    var startCard = el('div', { class: 'card', style: 'margin-top:14px' }, [el('h2', { text: t('pn_title') }),
      el('div', { class: 'row' }, [el('div', { style: 'flex:1;min-width:0' }, [el('b', { text: t('pn_ours') }), el('div', { class: 'd', text: t('pn_ours_d') })]),
        el('button', { class: 'toggle' + (p.ours ? ' on' : ''), onclick: function () { api('panel', { ours: !p.ours }).then(refresh).catch(fail); } })]),
      p.oppo_package ? el('p', { class: 'note warn', text: t('pn_oppo_pkg') }) : null]);
    main.appendChild(el('div', { class: 'grid g2' }, [el('div', {}, [el('div', { class: 'card' }, kids), drvCard(), startCard]), testCard()]));
  }
  function drvCard() {
    if (!S.driver || !DRV) return null;
    var x = DRV, cl = x.clients || {}, asio = x.asio_buffer;
    var low = (x.channels || []).filter(function (c) { return (c.db != null && c.db < 0) || c.muted; });
    var names = t('dv_ch').split('|');
    return el('div', { class: 'card', style: 'margin-top:14px' }, [
      el('div', { class: 'row', style: 'margin-bottom:4px' }, [el('h2', { style: 'margin:0', text: t('dv_title') }), el('span', { class: 'sp' }),
        cl.streaming ? pill('ok', t('dv_streaming')) : pill('', t('dv_idle'))]),
      cl.streaming ? el('div', { class: 'd', text: t('dv_via', cl.wdm, cl.asio) }) : null,
      cl.asio ? el('p', { class: 'note warn', text: t('dv_asio_busy') }) : null,
      x.clock && !x.clock.valid ? el('p', { class: 'note bad', text: t('dv_clock_bad') }) : null,
      low.length ? el('div', { class: 'note warn' }, [t('dv_vol_low', low.map(function (c) { return c.n ? names[c.n - 1] : t('dv_master'); }).join(', ')),
        el('div', { style: 'margin-top:8px' }, [el('button', { class: 'btn small', text: t('dv_all0'), onclick: function () {
          var p = Promise.resolve();
          low.forEach(function (c) { p = p.then(function () { return api('channel', { n: c.n, db: 0, muted: false }); }); });
          p.then(function () { toast(t('dv_all0_ok'), true); pollDriver(); }).catch(fail);
        } })])]) : null,
      bufferRow(t('dv_usb'), t('dv_usb_d'), x.usb_modes || [], x.usb_mode, function (m) { return t('um_' + m); }, 'usb_mode'),
      bufferRow(t('dv_asio_buf'), t('dv_asio_d') + (x.asio_min ? ' ' + t('dv_min', rateText(x.rate), x.asio_min) : ''), x.asio_sizes || [], asio, function (n) { return n ? t('dv_samples', n) : t('dv_auto'); }, 'asio_buffer'),
      asio && x.asio_min && asio < x.asio_min ? el('p', { class: 'note warn', text: t('dv_small') }) : null]);
  }

  // ---------------------------------------------------------------------------------------------- the driver (OPPO's control panel)
  function pollDriver() {
    if (PAGE !== 'sound') return;
    api('driver').then(function (x) { DRV = x; DRV_ERR = null; if (!busyInput()) render(); })
      .catch(function (e) { DRV = null; DRV_ERR = e.code || e.message; if (!busyInput()) render(); });
  }
  function setChannel(n, body) {
    body.n = n;
    return api('channel', body).then(function (r) { if (DRV) DRV.channels = r.channels; render(); }).catch(fail);
  }
  function bufferRow(name, desc, values, cur, label, key) {
    var sel = el('select', { onchange: function () {
      var body = {}; body[key] = +sel.value; sel.blur();
      api('buffers', body).then(function (r) { DRV = r; toast(t('dv_buf_set'), true); render(); }).catch(fail);
    } }, values.map(function (v) { var o = el('option', { value: String(v), text: label(v) }); if (v === cur) o.selected = true; return o; }));
    if (values.indexOf(cur) < 0) sel.appendChild(el('option', { value: '', text: String(cur), selected: true, disabled: true }));
    return el('div', { class: 'item kv' }, [el('div', {}, [el('div', { class: 'n', text: name }), desc ? el('div', { class: 'm', text: desc }) : null]), sel]);
  }


  // ---------------------------------------------------------------------------------------------- signal
  function pageSignal(main) {
    head(main, t('nav_signal'), t('signal_sub'));
    var x = SIG || {}, card = function (k, v, d) { return el('div', { class: 'card' }, [el('div', { class: 'k', text: k }), el('div', { class: 'v', text: v }), el('div', { class: 'd', text: d || '' })]); };
    if (!SIG) { main.appendChild(el('p', { class: 'note warn', text: SIG_ERR ? errText(SIG_ERR) : t('sig_novid') })); }
    main.appendChild(el('div', { class: 'grid g4' }, [
      card(t('sig_rate'), x.format ? (x.dsd || rateText(x.rate)) : '—', x.format || ''),
      card(t('sig_mode'), x.dac_mode || '—', x.mqa ? 'MQA' : ''),
      card(t('sig_vol'), x.volume != null ? String(x.volume) : '—', x.muted ? t('muted') : x.muted === false ? t('sound_on') : ''),
      card(t('sig_src'), x.dac_source || '—', 'vidinfo ' + (x.vidinfo || ''))]));
    main.appendChild(el('div', { class: 'card', style: 'margin-top:14px' }, [el('h2', { text: t('sig_hist') }),
      el('div', { class: 'log', text: HIST.length ? HIST.map(function (h) { return h.at.toLocaleTimeString() + ' · ' + h.key; }).join('\n') : t('sig_hist_none') }),
      el('p', { class: 'note', text: t('sig_note') })]));
  }

  // ---------------------------------------------------------------------------------------------- remote
  function act(name, value) { return api('action', { name: name, value: value }).then(function (r) { if (r && r.fixed) toast(t('vol_fixed')); return refresh(); }).catch(fail); }
  function pageOppo(main) {
    head(main, t('nav_oppo'), t('oppo_sub'));
    var o = S.oppo || {};
    if (!o.ip) { main.appendChild(el('p', { class: 'note warn', text: t('oppo_none_d') })); return; }
    var on = o.power === 'on';
    var left = el('div', { class: 'card' }, [
      el('div', { class: 'row' }, [el('div', {}, [el('div', { class: 'k', text: t('volume') }), el('div', { class: 'vol', text: o.muted ? t('muted') : o.volume != null ? String(o.volume) : '—' })]), el('span', { class: 'sp' }),
        el('div', { class: 'row' }, [el('button', { class: 'btn', disabled: !on, text: '−', onclick: function () { act('volume_down'); } }), el('button', { class: 'btn', disabled: !on, text: '+', onclick: function () { act('volume_up'); } }), el('button', { class: 'btn', disabled: !on, text: t('mute'), onclick: function () { act('mute'); } })])]),
      el('div', { class: 'bar', style: 'margin-top:16px' }, [el('i', { style: 'width:' + (o.volume || 0) + '%' })]),
      el('div', { class: 'remote', style: 'margin-top:18px' }, [
        el('button', { class: 'rk' + (on ? ' on' : ''), onclick: function () { act(on ? 'power_off' : 'power_on'); } }, [on ? t('power') : t('power_off_b'), el('small', { text: t('power_d') })]),
        el('button', { class: 'rk' + (o.input_id === 5 ? ' on' : ''), disabled: !on, onclick: function () { act('usb_dac'); } }, [t('in_usb'), el('small', { text: t('in_d') })]),
        el('button', { class: 'rk' + (o.input_id === 0 ? ' on' : ''), disabled: !on, onclick: function () { act('player'); } }, [t('in_player'), el('small', { text: t('in_d') })]),
        el('button', { class: 'rk', disabled: !on, onclick: function () { act('pure_audio'); } }, [t('pure'), el('small', { text: t('pure_d') })])])]);
    var right = el('div', { class: 'card' }, [el('h2', { text: t('oppo_about') }),
      el('div', { class: 'item' }, [el('div', { class: 'ic', text: 'ip' }), el('div', {}, [el('div', { class: 'n', text: o.ip }), el('div', { class: 'm', text: t('ip_ok') })]), o.error ? pill('bad', errText(o.error)) : pill('ok', t('ok'))]),
      el('div', { class: 'item' }, [el('div', { class: 'ic', text: 'ssh' }), el('div', {}, [el('div', { class: 'n', text: 'SSH' }), el('div', { class: 'm', text: t('ssh_d') })]), o.ssh ? pill('ok', t('ok')) : pill('', t('absent'))]),
      el('div', { class: 'item' }, [el('div', { class: 'ic', text: '8436' }), el('div', {}, [el('div', { class: 'n', text: 'vidinfo' }), el('div', { class: 'm', text: t('signal_sub') })]), o.vidinfo ? pill('ok', t('ok')) : pill('', t('absent'))]),
      el('p', { class: 'note', text: t('telnet_note') })]);
    main.appendChild(el('div', { class: 'grid g2' }, [left, right]));
  }

  // ---------------------------------------------------------------------------------------------- updates
  function toggle(key) {
    var on = !!(S.settings || {})[key];
    return el('button', { class: 'toggle' + (on ? ' on' : ''), onclick: function () { var b = {}; b[key] = !on; api('settings', b).then(function (s) { S = s; render(); }).catch(fail); } });
  }
  function pageUpdates(main) {
    head(main, t('nav_updates'), t('updates_sub'));
    var r = S.release || {}, d = S.device || {}, p = S.patch || {};
    var row = function (ic, name, meta, right) { return el('div', { class: 'item' }, [el('div', { class: 'ic' }, [icon(ic)]), el('div', {}, [el('div', { class: 'n', text: name }), el('div', { class: 'm', text: meta })]), right]); };
    var appNew = r.app && newer(r.app, S.app.version);
    var fwNew = d.present && d.firmware && r.firmware && d.firmware !== r.firmware && /^3\./.test(d.firmware);
    var patchNew = p.version && r.patch && newer(r.patch, p.version);
    main.appendChild(el('div', { class: 'card' }, [
      row('app', t('u_app'), t('u_installed', S.app.version, r.app || '?'), appNew ? el('button', { class: 'btn primary small', disabled: jobRunning(), text: t('update'), onclick: function () { api('updates/app', {}).then(refresh).catch(fail); } }) : pill('ok', t('up_to_date'))),
      row('chip', t('u_fw'), t('u_dac', d.present ? d.firmware : '—', r.firmware || '?'), fwNew ? el('button', { class: 'btn primary small', text: t('update'), onclick: function () { STEP = 3; go('setup'); } }) : d.present && d.firmware === r.firmware ? pill('ok', t('up_to_date')) : pill('', d.present ? fwInfo(d.firmware) : t('absent'))),
      row('patch', t('u_patch'), t('u_patch_m', p.version || '—', r.patch || '?'), patchNew ? el('button', { class: 'btn primary small', text: t('install'), onclick: function () { STEP = 1; go('setup'); } }) : p.version ? pill('ok', t('up_to_date')) : pill('', t('unknown'))),
      row('driver', t('u_driver'), t('u_driver_m', '3.34.0'), S.driver ? pill('ok', t('up_to_date')) : el('button', { class: 'btn small', text: t('install'), onclick: function () { STEP = 2; go('setup'); } }))]));
    main.appendChild(el('div', { class: 'row', style: 'margin-top:12px' }, [el('span', { class: 'sp' }), el('button', { class: 'btn small', text: t('check_now'), onclick: function () { api('updates/check', {}).then(function (s) { S = s; render(); toast(t('check_now') + ' ✓', true); }).catch(fail); } })]));
    var jp = jobPanel(['app_update']);
    if (jp) main.appendChild(jp);
    main.appendChild(el('div', { class: 'grid g2', style: 'margin-top:14px' }, [
      el('div', { class: 'card' }, [el('div', { class: 'row' }, [el('div', { style: 'flex:1;min-width:0' }, [el('b', { text: t('u_check') }), el('div', { class: 'd', text: t('u_check_d') })]), toggle('check_updates')])]),
      el('div', { class: 'card' }, [el('div', { class: 'row' }, [el('div', { style: 'flex:1;min-width:0' }, [el('b', { text: t('u_serve') }), el('div', { class: 'd', text: t('u_serve_d') })]), toggle('serve_patch')]),
        S.firewall === false ? el('div', { class: 'note warn' }, [t('fw_blocked'), ' ', el('button', { class: 'btn small', text: t('fw_allow'), onclick: function () { api('firewall', {}).then(function () { toast(t('fw_ok'), true); refresh(); }).catch(fail); } })])
          : S.firewall ? el('p', { class: 'note', text: t('fw_ok') }) : null])]));
  }

  // ---------------------------------------------------------------------------------------------- reset
  function pageReset(main) {
    head(main, t('nav_reset'), t('reset_sub'));
    var chk = function (key, title, desc) {
      return el('div', { class: 'chk' + (RESET[key] ? ' on' : ''), onclick: function () { RESET[key] = !RESET[key]; render(); } }, [el('div', { class: 'box2' }), el('div', {}, [el('b', { text: title }), el('p', { text: desc })])]);
    };
    var any = RESET.patch || RESET.firmware || RESET.format || RESET.driver;
    var left = el('div', { class: 'card' }, [chk('patch', t('r_patch'), t('r_patch_d')), chk('firmware', t('r_fw'), t('r_fw_d')), chk('format', t('r_fmt'), t('r_fmt_d')), chk('panel', t('r_panel'), t('r_panel_d')), chk('driver', t('r_drv'), t('r_drv_d')),
      CONFIRM === 'reset' ? el('div', { class: 'card', style: 'margin-top:14px;border-color:var(--danger)' }, [el('b', { text: t('r_confirm') }),
        el('div', { class: 'row', style: 'margin-top:10px' }, [el('span', { class: 'sp' }), el('button', { class: 'btn', text: t('cancel'), onclick: function () { CONFIRM = null; render(); } }),
          el('button', { class: 'btn danger', text: t('r_yes'), onclick: function () { CONFIRM = null; api('reset', RESET).then(refresh).catch(fail); } })])])
        : el('div', { class: 'row', style: 'margin-top:14px' }, [el('span', { class: 'sp' }), el('button', { class: 'btn danger', disabled: !any || jobRunning(), text: t('r_go'), onclick: function () { CONFIRM = 'reset'; render(); } })])]);
    var right = el('div', { class: 'card' }, [el('h2', { text: t('r_before') }), el('div', { class: 'log', text: t('r_steps') }), el('p', { class: 'note', text: t('r_note') }),
      el('details', { style: 'margin-top:12px' }, [el('summary', { class: 'd', style: 'cursor:pointer', text: t('r_stick') }), stickBox(true)])]);
    main.appendChild(el('div', { class: 'grid g2' }, [left, right]));
    var jp = jobPanel(['reset']);
    if (jp) main.appendChild(jp);
    main.appendChild(undoCard());
  }

  var UNDO = { region: null, drive: null, res: null };
  function undoCard() {
    if (UNDO.region == null) UNDO.region = (S.settings || {}).player_region || '';
    var sel = el('select', { onchange: function () { UNDO.region = sel.value; } },
      [el('option', { value: '', text: '—' })].concat(JB_REGIONS.map(function (r) { var op = el('option', { value: r, text: t('jk_r_' + r) }); if (UNDO.region === r) op.selected = true; return op; })));
    var kids = [el('h2', { text: t('un_title') }), el('p', { class: 'd', style: 'margin:0 0 10px', text: t('un_d') }),
      el('div', { class: 'item kv' }, [el('div', {}, [el('div', { class: 'n', text: t('un_region') }), el('div', { class: 'm', text: t('un_region_d') })]), sel])];
    if (DRIVES == null) { api('drives').then(function (d) { DRIVES = d; render(); }).catch(function () { DRIVES = []; }); kids.push(el('span', { class: 'spin' })); }
    else {
      if (!DRIVES.length) kids.push(el('p', { class: 'note warn', text: t('s2_no_drive') }));
      DRIVES.forEach(function (d) {
        var fat = /FAT32/i.test(d.fs || '');
        kids.push(el('div', { class: 'item' }, [el('div', { class: 'ic', text: d.drive.slice(0, 2) }),
          el('div', {}, [el('div', { class: 'n', text: (d.label || 'USB') + ' (' + d.drive + ')' }), el('div', { class: 'm', text: fat ? d.fs + ' · ' + Math.round((d.size || 0) / 1e9) + ' ' + t('gb') : t('jk_no_fat', d.drive, d.fs || '?') })]),
          el('button', { class: 'btn small', disabled: !fat || jobRunning(), text: t('un_make', d.drive.slice(0, 2)), onclick: function () {
            if (!UNDO.region) { toast(t('jk_pick_region')); return; }
            UNDO.drive = d.drive; UNDO.res = null;
            api('undo/stick', { drive: d.drive, region: UNDO.region }).then(refresh).catch(fail);
          } })]));
      });
    }
    var jp = jobPanel(['undo']);
    if (jp) kids.push(jp);
    kids.push(el('div', { class: 'log', style: 'margin-top:10px', text: t('un_steps') }));
    var drive = UNDO.drive || (DRIVES && DRIVES[0] && DRIVES[0].drive);
    if (drive) kids.push(el('div', { style: 'margin-top:10px' }, [el('button', { class: 'btn small', text: t('un_read', drive.slice(0, 2)), onclick: function () {
      api('undo/stick?drive=' + encodeURIComponent(drive)).then(function (r) { UNDO.res = r; render(); }).catch(fail);
    } })]));
    var r = UNDO.res;
    if (r) {
      kids.push(el('p', { class: 'note ' + (r.done ? '' : r.log ? 'bad' : 'warn'), text: r.done ? t('un_ok') : r.log ? t('un_fail') : t('un_none') }));
      if (r.log) kids.push(el('div', { class: 'log', style: 'margin-top:8px', text: r.log }));
    }
    kids.push(el('p', { class: 'note bad', text: t('jk_warn') }));
    return el('div', { class: 'card', style: 'margin-top:14px' }, kids);
  }

  // ---------------------------------------------------------------------------------------------- start
  document.documentElement.lang = LANG;
  render();
  refresh().then(pollSignal);
  setInterval(function () { if (!busyInput()) refresh(); }, 3000);
  setInterval(function () { if (jobRunning()) api('job').then(function (j) { S.job = j; if (!busyInput()) render(); }).catch(function () { /* next */ }); }, 800);
  setInterval(pollSignal, 2500);
  setInterval(pollStick, 3000);
  setInterval(pollDriver, 2000);
  pollDriver();
})();
