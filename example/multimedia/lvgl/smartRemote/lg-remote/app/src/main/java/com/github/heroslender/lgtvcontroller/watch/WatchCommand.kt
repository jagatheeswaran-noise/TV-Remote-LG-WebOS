package com.github.heroslender.lgtvcontroller.watch

/**
 * Represents a command received from the watch interface
 */
data class WatchCommand(
    val type: CommandType,
    val data: String? = null
)

/**
 * Types of commands that can be received from the watch
 */
enum class CommandType {
    // Remote control commands
    POWER,
    VOLUME_UP,
    VOLUME_DOWN,
    MUTE,
    CHANNEL_UP,
    CHANNEL_DOWN,
    
    // Navigation commands
    UP,
    DOWN,
    LEFT,
    RIGHT,
    OK,
    BACK,
    EXIT,
    HOME,
    
    // Additional commands
    INFO,
    SOURCE,
    MENU,
    QMENU,
    
    // App launch commands
    LAUNCH_APP,  // data contains app name like "Netflix", "YouTube", etc.
    
    // Remote selection
    SELECT_REMOTE,  // data contains remote name like "Living Room TV"
    
    // Unknown/Invalid
    UNKNOWN;
    
    companion object {
        /**
         * Parse command type from string received from watch
         */
        fun fromString(command: String): CommandType {
            return when (command.uppercase()) {
                "POWER" -> POWER
                "VOL_UP", "VOLUME_UP", LV_SYMBOL_VOLUME_MAX -> VOLUME_UP
                "VOL_DOWN", "VOLUME_DOWN", LV_SYMBOL_VOLUME_MID -> VOLUME_DOWN
                "MUTE", LV_SYMBOL_MUTE -> MUTE
                "CH_UP", "CHANNEL_UP" -> CHANNEL_UP
                "CH_DOWN", "CHANNEL_DOWN" -> CHANNEL_DOWN
                "UP", "⯅" -> UP
                "DOWN", "⯆" -> DOWN
                "LEFT", "⯇" -> LEFT
                "RIGHT", "⯈" -> RIGHT
                "OK", "ENTER" -> OK
                "BACK" -> BACK
                "EXIT" -> EXIT
                "HOME" -> HOME
                "INFO" -> INFO
                "SOURCE" -> SOURCE
                "MENU" -> MENU
                "QMENU" -> QMENU
                // App names
                "YOUTUBE" -> LAUNCH_APP
                "NETFLIX" -> LAUNCH_APP
                "PRIME" -> LAUNCH_APP
                "ZEE5" -> LAUNCH_APP
                "HOTSTAR" -> LAUNCH_APP
                "JIOTV" -> LAUNCH_APP
                else -> UNKNOWN
            }
        }
        
        // LVGL symbols that might come from the C code
        private const val LV_SYMBOL_VOLUME_MAX = "\uF028"
        private const val LV_SYMBOL_VOLUME_MID = "\uF027"
        private const val LV_SYMBOL_MUTE = "\uF026"
    }
}

/**
 * Parser for watch commands received over UART
 */
object WatchCommandParser {
    /**
     * Parse a command string from the watch interface
     * Expected format: "COMMAND:DATA" or just "COMMAND"
     * Examples:
     * - "POWER"
     * - "VOLUME_UP"
     * - "LAUNCH_APP:Netflix"
     * - "SELECT_REMOTE:Living Room TV"
     */
    fun parse(rawCommand: String): WatchCommand? {
        if (rawCommand.isBlank()) return null
        
        val parts = rawCommand.trim().split(":", limit = 2)
        val commandStr = parts[0].trim()
        val data = parts.getOrNull(1)?.trim()
        
        val type = CommandType.fromString(commandStr)
        
        // If command type is UNKNOWN but looks like an app name, treat as LAUNCH_APP
        if (type == CommandType.UNKNOWN && isAppName(commandStr)) {
            return WatchCommand(CommandType.LAUNCH_APP, commandStr)
        }
        
        // If command came with data and is a LAUNCH_APP type from companion, use the data
        if (type == CommandType.LAUNCH_APP && data != null) {
            return WatchCommand(CommandType.LAUNCH_APP, data)
        }
        
        return if (type != CommandType.UNKNOWN) {
            WatchCommand(type, data)
        } else {
            null
        }
    }
    
    private fun isAppName(str: String): Boolean {
        val appNames = listOf("YOUTUBE", "NETFLIX", "PRIME", "ZEE5", "HOTSTAR", "JIOTV")
        return appNames.contains(str.uppercase())
    }
}
