#pragma once

/**
 * @brief Queues a console command, as if the player had typed it. Call it from the main thread.
 */
void RunConsoleCommand(const char* acpCommand) noexcept;
