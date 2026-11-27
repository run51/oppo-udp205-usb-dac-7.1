on tile[XUA_AUDIO_IO_TILE_NUM]: {
    unsafe
    {
        uc_oppo_link = (chanend) c_oppo_link;
    }
}
on tile[XUA_XUD_TILE_NUM]: oppo_supervisor(c_oppo_link, c_oppo_recover, c_oppo_watch);
on tile[XUA_AUDIO_IO_TILE_NUM]: oppo_mclk_watch(c_oppo_watch);
on tile[XUA_XUD_TILE_NUM]: oppo_player_link();
on tile[0]: oppo_recovery(c_oppo_recover);
#if XUA_I2S_BCLK_SOFT
on tile[XUA_AUDIO_IO_TILE_NUM]: xua_bclk_soft_task();
#endif
