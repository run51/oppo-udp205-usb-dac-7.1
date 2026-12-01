#!/bin/sh
# OPPO UDP-205, the all-in-one stick that OPPO DAC 7.1 (Windows) and OPPO USB Music write for a player not jailbroken
# yet: this folder's install.sh and oppo-dac71/ (the player patch), the community's Auto_jb (jb_stk_bdpprog.sh and its
# two firmware files at the stick's root), and AutoScript.TSS starting this script.
#   1st start (OPPO's own firmware): the player's memory backed up to NAND_backup/ (the dd list of the community's NAND
#       dump), then Auto_jb: OPPO's firmware update with the jailbroken main program; the player restarts by itself;
#   2nd start (jailbroken): the player patch (install.sh); then the tray opens;
#   later starts, or after a failure: nothing (the app writes the stick again).
# A patch stick alone (install.sh started by AutoScript.TSS) does not use this file.
S=/mnt/sda1
L=$S/oppo-dac71-setup.log
say() { echo "$*" >> $L; sync; }
tray() { echo -e "drv.ir.rx.sq 0xaf000\nquit" | cliprog; }
grep -q "^ALL DONE" $L 2>/dev/null && exit 0
grep -q "FAILED:" $L 2>/dev/null && exit 0     # (stopped: the app makes the stick again)
if [ ! -f /usr/local/bin/bdpprog.1 ]; then
  say "start 1: OPPO's own firmware ($(cat /proc/version 2>/dev/null | cut -c1-40))"
  if [ ! -f $S/NAND_backup/done ]; then
    say "backup of the player's memory"
    mkdir -p $S/NAND_backup
    ok=1; n=1
    for name in boot_1 part_info_1 part_info_2 mac_addr_1 mac_addr_2 key_block_1 key_block_2 fe_bin_1 fe_bin_2 fe_test_data fe_parameters fe_power_curve kernel_1 kernel_2 initrd_1 rootfs_normal_1 rootfs_enc_it_1 upg_status fast_init_logo fast_init_param log_raw set_raw ubi0; do
      dd if=/dev/mtd$n of=$S/NAND_backup/$name.bin 2>/dev/null || { ok=0; say "  mtd$n ($name) FAILED"; }
      n=$((n+1))
    done
    cp /acfg/sm.dat $S/NAND_backup/ 2>/dev/null || say "  sm.dat not copied"
    sync; sync
    if [ $ok = 1 ]; then echo ok > $S/NAND_backup/done; sync; say "backup: done"; else say "BACKUP FAILED: nothing else done"; tray; exit 1; fi
  fi
  say "jailbreak (Auto_jb)"
  sh $S/AutoScript/jb_stk_bdpprog.sh
  if grep -q "JB successfuly done" $S/install_jb.log 2>/dev/null; then
    say "jailbreak: started, the player updates and restarts by itself (then the patch)"
    exit 0
  fi
  say "JAILBREAK FAILED: see install_jb.log (the player keeps OPPO's firmware)"
  tray; exit 1
fi
say "start 2: jailbroken"
sh $S/AutoScript/install.sh
say "patch: $(cat $S/oppo-dac71-result.txt 2>/dev/null)"
say "ALL DONE"
sync
tray
