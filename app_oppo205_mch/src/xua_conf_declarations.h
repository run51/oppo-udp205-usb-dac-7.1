// Channel between the audio tile (AudioHwConfig) and the player link on tile 1.
chan c_oppo_link;
// Revert request from tile 1 (USB watchdog, the player's I2C command) to the flash tile.
chan c_oppo_recover;
// MCLK watch (tile 0, diagnostic) to the player link: register values.
chan c_oppo_watch;
