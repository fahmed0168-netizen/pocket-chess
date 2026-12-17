# Pocket Chess

A small, offline chess app for Windows and Android. No account, ads, or internet permission. The Windows app uses Win32/GDI and the Android app draws through a software Canvas. Both use the same C++17 rules and built-in engine.

## Install

- **Windows (64-bit):** Download `PocketChess-1.0.0-win64.zip` from this repository's releases, unzip it, and open `PocketChess.exe`. No installation or added runtime is needed.
- **Android 7.0 and later:** Download `PocketChess-1.0.0.apk` and open it to install. The APK includes 32-bit ARM, 64-bit ARM and 64-bit x86. Android may ask you to allow installs from the app you used to download the APK.

## Play and study

- New Game: play the engine as White or Black, share one device with another player, or analyze a position. Tap or click a piece and then its target. If a pawn promotes, choose queen, rook, bishop or knight.
- Settings: choose a board color, piece set, clock, sound and legal-move markers. White moves first; the clock starts with the first move (or immediately if the engine plays White). Settings apply for the current session. Save PGN to keep a game.
- The draw button is available when a 50-move or threefold claim is legal. If the claim depends on an intended move, choose Claim Draw and then select that move. Fivefold repetition and 75 moves without a pawn move or capture are automatic; checkmate takes precedence.
- Use Hint to get a move suggestion and an evaluation. The evaluation is positive for White. Open a standard PGN main line or load a six-field FEN into the analysis board. PGN import handles one game per file (up to 256 KB or 2,048 plies), ignoring comments and sidelines.
- Review Game evaluates each move, annotates its SAN and lets you step through the board. White and Black accuracy averages exclude moves found in the small built-in opening book. Labels and accuracy are engine-based estimates, not Chess.com's formula. Results can change with engine strength and search time.

## Optional Windows UCI engine

Open **Engine > Browse for a UCI engine** and select a trusted executable. It must be compatible with your Windows system and CPU. No external engine is bundled. The app shows the engine's name and author under **External engine details** and maps the strength selector to standard UCI Elo or Skill Level options if the engine reports them. If the executable is missing, doesn't complete a handshake, exits, times out, or returns an illegal move, the built-in engine takes over and the app says why. Android uses the built-in engine only.

## Build and test

- Windows: run `windows/build.sh` with `MINGW_BIN` pointing to an llvm-mingw x86-64 toolchain's `bin` directory.
- Android: run `android/build.sh` with JDK 21, Android NDK r28c, SDK Build Tools 35, an Android platform jar and your own APK signing keystore. The script lists the required environment values. No signing secrets are in this repository.
- Core tests: `g++ -std=c++17 -O2 -pthread chess.cpp engine.cpp tests/core.cpp -o chess-test && ./chess-test`. The reference positions are from the [Chess Programming Wiki perft suite](https://www.chessprogramming.org/Perft_Results). Tests also exercise special rules, PGN import/export, a full engine game and review.
- Chessnut piece artwork: Alexis Luengas, Apache 2.0. Credits and license are in `art/`.
