# Pocket Chess

A small, offline chess app for Windows and Android. No account or ads. Android has no network permission. Windows goes online only when you request the optional engine download. The Windows app uses Win32/GDI and the Android app draws through a software Canvas. Both use the same C++17 rules and built-in engine.

## Install

- **Windows (64-bit):** Download `PocketChess-1.1.0-win64.zip` from this repository's releases, unzip it, and open `PocketChess.exe`. No installation or added runtime is needed.
- **Android 7.0 and later:** Download `PocketChess-1.1.0.apk` and open it to install. The APK includes 32-bit ARM, 64-bit ARM and 64-bit x86. Android may ask you to allow installs from the app you used to download the APK.

## Play and study

- New Game: play the engine as White or Black, share one device with another player, or analyze a position. Drag a piece, or tap/click it and then its target. The piece lifts as you drag and eases onto the destination (or back to its square if the move is illegal). If a pawn promotes, choose queen, rook, bishop or knight.
- Appearance: preview four piece sets and eight board colors, and toggle dark mode. Appearance is saved on the device. Settings has clock controls, sound and legal-move markers. White moves first; the clock starts with the first move (or immediately if the engine plays White). Settings apply for the current session. Save PGN to keep a game.
- The draw button is available when a 50-move or threefold claim is legal. If the claim depends on an intended move, choose Claim Draw and then select that move. Fivefold repetition and 75 moves without a pawn move or capture are automatic; checkmate takes precedence.
- Use Hint to get a move suggestion and an evaluation. The evaluation is positive for White. Open a standard PGN main line or load a six-field FEN into the analysis board. PGN import handles one game per file (up to 256 KB or 2,048 plies), ignoring comments and sidelines.
- The two-column move history scrolls and lets you select any move to see that position without undoing the game. Use Live to return. Review Game evaluates each move, annotates its SAN and shows the labels in the same history. White and Black accuracy averages exclude moves found in the small built-in opening book. Labels and accuracy are engine-based estimates, not Chess.com's formula. Results can change with engine strength and search time.

## Optional Windows UCI engine

On Windows, open **Engine > Download Stockfish 17.1 (65 MB)** to get the official generic x64/SSE2 package from [Stockfish](https://github.com/official-stockfish/Stockfish/releases/tag/sf_17.1). Pocket Chess checks the pinned SHA-256 and performs a UCI test before installing it into the app’s per-user engines folder. The conventional generic x64 build targets older PCs without AVX2 or POPCNT. You can also choose **Import a local UCI engine** and select a trusted executable. It must be compatible with your Windows system and CPU. No external engine is bundled, and no download runs automatically. The app shows the engine's name and author under **External engine details** and maps the strength selector to standard UCI Elo or Skill Level options if the engine reports them. If the executable is missing, doesn't complete a handshake, exits, times out, or returns an illegal move, the built-in engine takes over and the app says why. Android uses the built-in engine only.

## Build and test

- Windows: run `windows/build.sh` with `MINGW_BIN` pointing to an llvm-mingw x86-64 toolchain's `bin` directory.
- Android: run `android/build.sh` with JDK 21, Android NDK r28c, SDK Build Tools 35, an Android platform jar and your own APK signing keystore. The script lists the required environment values. No signing secrets are in this repository.
- Core tests: `g++ -std=c++17 -O2 -pthread chess.cpp engine.cpp tests/core.cpp -o chess-test && ./chess-test`. The reference positions are from the [Chess Programming Wiki perft suite](https://www.chessprogramming.org/Perft_Results). Tests also exercise special rules, PGN import/export, a full engine game and review.
- The engine catalog uses Mark Adler’s puff ZIP/DEFLATE reader from zlib; notice in `windows/thirdparty/puff.h`.
- Chessnut piece artwork: Alexis Luengas, Apache 2.0. Credits and license are in `art/`.
