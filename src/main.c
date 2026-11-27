#include <math.h>
#include <stdio.h>
#include <string.h>
#include "funcoes.h"
#include "invasao.h"
#include "iafight.h"

static bool TryUseAssetBase(const char *baseDirectory)
{
    if (baseDirectory == NULL || baseDirectory[0] == '\0') return false;

    char assetsDirectory[1024];
    snprintf(assetsDirectory, sizeof(assetsDirectory), "%s/assets", baseDirectory);
    if (!DirectoryExists(assetsDirectory)) return false;

    return ChangeDirectory(baseDirectory) && DirectoryExists("assets");
}

static bool ConfigureAssetDirectory(void)
{
    if (DirectoryExists("assets")) return true;

    const char *applicationDirectory = GetApplicationDirectory();
    if (applicationDirectory == NULL || applicationDirectory[0] == '\0') return false;

    char candidate[1024];

    /* Pacotes portaveis e instalador do Windows. */
    if (TryUseAssetBase(applicationDirectory)) return true;

    /* Bundle do macOS: ELIRA.app/Contents/MacOS -> Contents/Resources/assets. */
    snprintf(candidate, sizeof(candidate), "%s/../Resources", applicationDirectory);
    if (TryUseAssetBase(candidate)) return true;

    /* Build local: build/bin -> raiz ou pasta instalada adjacente. */
    snprintf(candidate, sizeof(candidate), "%s/..", applicationDirectory);
    if (TryUseAssetBase(candidate)) return true;

    fprintf(stderr, "[ASSETS] Pasta assets nao encontrada. Executavel: %s\n",
            applicationDirectory);
    return false;
}

static bool ValidateRequiredAssets(void)
{
    const char *required[] = {
        "assets/fonts/GeistPixel-Square.ttf",
        "assets/sprites/disquete.png",
        "assets/sprites/cd.png",
        "assets/sprites/ssd.png",
        "assets/sprites/elira_portrait.png",
        "assets/sprites/menu/capa_elira.png",
        "assets/sprites/menu/capa_logo.png",
        "assets/som/ambient.wav",
        "assets/sprites/invasao/elira_sheet.png",
        "assets/sprites/invasao/elira_fx.png",
        "assets/sprites/invasao/elira_rostos.png",
        "assets/sprites/invasao/inimigos.png",
        "assets/sprites/invasao/boss_1990.png",
        "assets/sprites/invasao/boss_2008.png",
        "assets/sprites/invasao/boss_2026.png",
        "assets/sprites/invasao/boss_2048.png",
        IAF_ELIRA_ATLAS,
        IAF_ELIRA_ATLAS_V2,
        IAF_CLAUDINHO_ATLAS,
        IAF_CODINHO_ATLAS,
        IAF_GRAV_ATLAS,
        IAF_IARA_ATLAS,
        IAF_AURA67_ATLAS,
        IAF_LIA_ATLAS,
        IAF_PROFUNDINHO_ATLAS,
        "assets/sprites/iafight/arena_vice2026.png",
        IAF_AUDIO_DIR "musica_menu.ogg",
        IAF_AUDIO_DIR "musica_vice2026.ogg",
        IAF_AUDIO_DIR "musica_cesar_brum.mp3",
        IAF_AUDIO_DIR "musica_tiradentes.ogg",
        IAF_AUDIO_DIR "musica_marco_zero.mp3",
        "assets/sprites/iafight/arena_cesar.png",
        "assets/sprites/iafight/arena_cesar_tiradentes.png",
        "assets/sprites/iafight/arena_china.png",
        "assets/sprites/iafight/arena_marco_zero.png"
    };
    bool valid = true;

    for (int i = 0; i < (int)(sizeof(required) / sizeof(required[0])); i++)
    {
        if (!FileExists(required[i]))
        {
            fprintf(stderr, "[ASSETS] Recurso obrigatorio ausente: %s\n", required[i]);
            valid = false;
        }
    }

    if (valid) printf("[ASSETS] Todos os recursos obrigatorios foram encontrados.\n");
    return valid;
}

int main(int argc, char **argv)
{
    GameState game = {0};

    /* Mantem assets/... valido em pacotes portaveis, instaladores e .app. */
    bool assetsReady = ConfigureAssetDirectory();
    if (argc > 1 && strcmp(argv[1], "--verify-assets") == 0)
    {
        return assetsReady && ValidateRequiredAssets() ? 0 : 1;
    }

#if defined(PLATFORM_WEB)
    /* No navegador o canvas acompanha o tamanho da aba; o jogo continua
       desenhado em 1280x720 e e escalonado com faixas pretas (ver passo 2). */
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
#else
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
#endif
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "ELIRA - Escape Run Temporal");
    /* ESC e tratado pela interface do jogo, nunca como encerramento imediato. */
    SetExitKey(KEY_NULL);
    InitAudioDevice();

#if defined(PLATFORM_WEB)
    /* Recupera o ranking salvo no navegador antes de qualquer leitura. */
    WebStorageInit();
#endif

    /* Localiza, valida e calibra a fonte configurada em constantes.h (GAME_FONT_FILE) */
    GameFontAvailable();

    LoadEliraPortrait();
    LoadRewardSprites();
    LoadMenuCover();

    EnsureAmbientMusicFile();

    Music ambientBgm = {0};
    bool bgmLoaded = false;
    const char *bgmFile = FileExists("assets/som/ambient.wav") ? "assets/som/ambient.wav" : "assets/ambient.wav";
    if (FileExists(bgmFile))
    {
        ambientBgm = LoadMusicStream(bgmFile);
        if (ambientBgm.stream.buffer != NULL)
        {
            ambientBgm.looping = true;
            SetMusicVolume(ambientBgm, 0.45f);
            PlayMusicStream(ambientBgm);
            bgmLoaded = true;
        }
    }

    /* Buffer virtual de renderizacao para escalonamento perfeito em qualquer resolucao/fullscreen */
    RenderTexture2D target = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);

    SetTargetFPS(60);
    game.screen = SCREEN_TITLE;
    ResetDemo(&game);

#if defined(PLATFORM_WEB)
    /* No navegador o pedido de saida e tratado dentro do loop (volta ao menu). */
    while (!WindowShouldClose())
#else
    while (!WindowShouldClose() && !game.exitRequested)
#endif
    {
#if defined(PLATFORM_WEB)
        /* Encerrar o loop congelaria a pagina: qualquer pedido de saida volta ao menu. */
        if (game.exitRequested)
        {
            game.exitRequested = false;
            game.phaseMenuOpen = false;
            game.screen = SCREEN_TITLE;
        }
#endif
        float delta = GetFrameTime();
        if (game.messageTimer > 0) game.messageTimer -= delta;

        if (bgmLoaded)
        {
            SetMusicVolume(ambientBgm, (game.musicMuted || game.screen == SCREEN_INVASION || game.screen == SCREEN_IAFIGHT) ? 0.0f : g_musicVolume);
            UpdateMusicStream(ambientBgm);
        }

        /* Alternar tela cheia globalmente com F11 ou Alt+Enter */
        if (IsKeyPressed(KEY_F11) || ((IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) && IsKeyPressed(KEY_ENTER)))
        {
            ToggleFullscreen();
        }

        /* Alternar audio com tecla M ou clique no HUD */
        Rectangle audioHudBtn = {840, 665, 175, 40};
        bool musicKeyBlocked = ScreenWantsTextInput(&game);
        bool toggleAudio = !game.phaseMenuOpen &&
                           ((IsKeyPressed(KEY_M) && !musicKeyBlocked) ||
                            ((game.screen == SCREEN_ROOM || game.screen == SCREEN_ROOM_2 ||
                              game.screen == SCREEN_ROOM_2008 || game.screen == SCREEN_ROOM_2026) &&
                             Clicked(audioHudBtn)));
        if (toggleAudio)
        {
            game.musicMuted = !game.musicMuted;
            if (bgmLoaded)
            {
                SetMusicVolume(ambientBgm, (game.musicMuted || game.screen == SCREEN_INVASION || game.screen == SCREEN_IAFIGHT) ? 0.0f : g_musicVolume);
            }
            SetMessage(&game, game.musicMuted ? "Música ambiente desativada [Mudo]."
                                              : "Música ambiente ativada.");
        }

        /* O modal pausa completamente a tela atual e impede cliques por baixo dele. */
        bool phaseControlsCapturedInput = UpdatePhaseControls(&game);
        if (!phaseControlsCapturedInput) switch (game.screen)
        {
            case SCREEN_TITLE:
                if (Clicked((Rectangle){86, 326, 350, 54}))
                {
                    game.screen = SCREEN_PLAYER_NAME;
                }
                else if (Clicked((Rectangle){86, 392, 350, 54}))
                {
                    InvEnter(&game);
                }
                else if (Clicked((Rectangle){86, 458, 350, 54}))
                {
                    IafEnter(&game);
                }
                else if (Clicked((Rectangle){86, 524, 350, 50}))
                {
                    game.screen = SCREEN_SETTINGS;
                }
                break;
            case SCREEN_SETTINGS:
                UpdateSettings(&game, &ambientBgm, bgmLoaded);
                break;
            case SCREEN_PLAYER_NAME:
                UpdatePlayerName(&game);
                if (Clicked((Rectangle){490, 470, 300, 58}) || IsKeyPressed(KEY_ENTER))
                {
                    if (game.playerNameLength == 0)
                    {
                        strcpy(game.playerName, "OPERADOR");
                        game.playerNameLength = (int)strlen(game.playerName);
                    }
                    game.message[0] = '\0';
                    game.messageTimer = 0.0f;
                    InitCinematicIntro(&game);
                    game.screen = SCREEN_CINEMATIC_INTRO;
                }
                else if (Clicked((Rectangle){490, 600, 300, 54}) || IsKeyPressed(KEY_ESCAPE))
                {
                    game.message[0] = '\0';
                    game.messageTimer = 0.0f;
                    game.screen = SCREEN_TITLE;
                }
                break;
            case SCREEN_CINEMATIC_INTRO:
                UpdateCinematicIntro(&game);
                break;
            case SCREEN_INTRO:
                if (Clicked((Rectangle){490, 575, 300, 58}) ||
                    IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    ResetDemo(&game);
                    game.screen = SCREEN_ROOM_2;
                }
                break;
            case SCREEN_INTRO_2008:
                if (Clicked((Rectangle){490, 575, 300, 58}) ||
                    IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    game.year2008Unlocked = true;
                    game.journalYearTab = 1;
                    game.journalPage = 0;
                    game.screen = SCREEN_ROOM_2008;
                    SetMessage(&game, "Salto temporal concluído: Escritório de Vigilância // ANO 2008.");
                }
                break;
            case SCREEN_INTRO_2026:
                if (Clicked((Rectangle){490, 575, 300, 58}) ||
                    IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    game.year2026Unlocked = true;
                    game.journalYearTab = 2;
                    game.journalPage = 0;
                    game.screen = SCREEN_ROOM_2026;
                    SetMessage(&game, "Salto temporal concluído: Redação Digital // ANO 2026.");
                }
                break;
            case SCREEN_INTRO_2046:
                if (Clicked((Rectangle){490, 575, 300, 58}) ||
                    IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    InitTerminal2046(&game);
                    game.screen = SCREEN_TERMINAL_2046;
                    SetMessage(&game, "Salto temporal concluído: Terminal de Recuperação // ANO 2048.");
                }
                break;
            case SCREEN_INTRO_2048:
                if (Clicked((Rectangle){490, 575, 300, 58}) ||
                    IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    game.year2048Unlocked = true;
                    game.journalYearTab = 3;
                    game.journalPage = 0;
                    InitFinalDialogue(&game);
                    game.screen = SCREEN_FINAL_DIALOGUE;
                }
                break;
            case SCREEN_ROOM:
                UpdateRoom(&game);
                break;
            case SCREEN_TERMINAL:
                UpdateTerminal(&game);
                break;
            case SCREEN_RESULT:
            {
                Rectangle btnNext, btnRestart, btnMenu;
                GetRewardScreenButtons(&btnNext, &btnRestart, &btnMenu);

                if (Clicked(btnNext) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
                {
                    game.screen = SCREEN_INTRO_2046;
                }
                else if (Clicked(btnRestart))
                {
                    game.foundCalendar = false;
                    game.foundBooks = false;
                    game.foundDrawer = false;
                    game.foundBlueprint = false;
                    game.foundTape = false;
                    game.codeLength = 0;
                    game.code[0] = '\0';
                    game.journalYearTab = 2;
                    game.screen = SCREEN_ROOM;
                }
                else if (Clicked(btnMenu) || IsKeyPressed(KEY_ESCAPE))
                {
                    game.screen = SCREEN_TITLE;
                }
                break;
            }
            case SCREEN_ROOM_2:
                UpdateRoom2(&game);
                break;
            case SCREEN_MEMORY_1990:
                UpdateMemory1990(&game);
                break;
            case SCREEN_PUZZLE_FILES:
                UpdatePuzzleFiles(&game);
                break;
            case SCREEN_RESULT_2:
                UpdateResult2(&game);
                break;
            case SCREEN_ROOM_2008:
                UpdateRoom2008(&game);
                break;
            case SCREEN_PUZZLE_2008:
                UpdatePuzzle2008(&game);
                break;
            case SCREEN_RESULT_2008:
                UpdateResult2008(&game);
                break;
            case SCREEN_ROOM_2026:
                UpdateRoom2026(&game);
                break;
            case SCREEN_RESULT_2026:
                UpdateResult2026(&game);
                break;
            case SCREEN_TERMINAL_2046:
                UpdateTerminal2046(&game);
                break;
            case SCREEN_RESULT_2046:
                UpdateResult2046(&game);
                break;
            case SCREEN_INVASION:
                InvUpdate(&game, delta);
                break;
            case SCREEN_IAFIGHT:
                IafUpdate(&game, delta);
                break;
            case SCREEN_FINAL_DIALOGUE:
                UpdateFinalDialogue(&game);
                break;
            case SCREEN_FINAL_ENDING:
                UpdateFinalEnding(&game);
                break;
            case SCREEN_RANKING:
                UpdateRanking(&game);
                break;
            case SCREEN_FAILURE:
                FinalizeFailedRun(&game);   /* Final Ruim gravado uma unica vez no TXT */
                if (Clicked((Rectangle){490, 460, 300, 60}) || IsKeyPressed(KEY_ENTER))
                {
                    ResetDemo(&game);
                    game.screen = SCREEN_ROOM_2;
                }
                else if (Clicked((Rectangle){520, 550, 240, 48}) || IsKeyPressed(KEY_ESCAPE))
                    game.screen = SCREEN_TITLE;
                break;
        }

        /* 1. Renderiza o jogo na textura virtual (1280x720) */
        BeginTextureMode(target);
        ClearBackground(VOID_COLOR);
        switch (game.screen)
        {
            case SCREEN_TITLE: DrawTitle(); break;
            case SCREEN_SETTINGS: DrawSettings(&game); break;
            case SCREEN_PLAYER_NAME: DrawPlayerName(&game); break;
            case SCREEN_CINEMATIC_INTRO: DrawCinematicIntro(&game); break;
            case SCREEN_INTRO: DrawIntro(&game); break;
            case SCREEN_INTRO_2008: DrawIntro2008(&game); break;
            case SCREEN_INTRO_2026: DrawIntro2026(&game); break;
            case SCREEN_INTRO_2046: DrawIntro2046(&game); break;
            case SCREEN_INTRO_2048: DrawIntro2048(&game); break;
            case SCREEN_ROOM:
                DrawRoom(&game);
                DrawHud(&game);
                if (game.journalOpen) DrawJournal(&game);
                break;
            case SCREEN_TERMINAL: DrawTerminal(&game); break;
            case SCREEN_RESULT: DrawResult(&game); break;
            case SCREEN_ROOM_2:
                DrawRoom2(&game);
                DrawHudRoom2(&game);
                if (game.journalOpen) DrawJournal(&game);
                break;
            case SCREEN_MEMORY_1990:
                DrawRoom2(&game);
                DrawMemory1990(&game);
                break;
            case SCREEN_PUZZLE_FILES:
                DrawRoom2(&game);
                DrawPuzzleFiles(&game);
                break;
            case SCREEN_RESULT_2:
                DrawResult2(&game);
                break;
            case SCREEN_ROOM_2008:
                DrawRoom2008(&game);
                DrawHudRoom2008(&game);
                if (game.activeDocument2008 >= 0) DrawDocumentViewer2008(&game);
                if (game.journalOpen) DrawJournal(&game);
                break;
            case SCREEN_PUZZLE_2008:
                DrawPuzzle2008(&game);
                if (game.activeDocument2008 >= 0) DrawDocumentViewer2008(&game);
                break;
            case SCREEN_RESULT_2008:
                DrawResult2008(&game);
                break;
            case SCREEN_ROOM_2026:
                DrawRoom2026(&game);
                DrawHudRoom2026(&game);
                if (game.journalOpen) DrawJournal(&game);
                break;
            case SCREEN_RESULT_2026:
                DrawResult2026(&game);
                break;
            case SCREEN_TERMINAL_2046:
                DrawTerminal2046(&game);
                if (game.journalOpen) DrawJournal(&game);
                break;
            case SCREEN_RESULT_2046:
                DrawResult2046(&game);
                break;
            case SCREEN_INVASION:
                InvDraw();
                break;
            case SCREEN_IAFIGHT:
                IafDraw();
                break;
            case SCREEN_FINAL_DIALOGUE:
                DrawFinalDialogue(&game);
                break;
            case SCREEN_FINAL_ENDING:
                DrawFinalEnding(&game);
                break;
            case SCREEN_RANKING:
                DrawRanking(&game);
                break;
            case SCREEN_FAILURE: DrawFailure(); break;
        }
        DrawPhaseControls(&game);
        EndTextureMode();

        /* 2. Desenha a textura escalonada para a janela atual / tela cheia */
        BeginDrawing();
        ClearBackground(BLACK);
        int screenW = GetScreenWidth();
        int screenH = GetScreenHeight();
        float scale = fminf((float)screenW / SCREEN_WIDTH, (float)screenH / SCREEN_HEIGHT);
        Rectangle sourceRec = { 0.0f, 0.0f, (float)target.texture.width, -(float)target.texture.height };
        Rectangle destRec = {
            (screenW - (SCREEN_WIDTH * scale)) * 0.5f,
            (screenH - (SCREEN_HEIGHT * scale)) * 0.5f,
            SCREEN_WIDTH * scale,
            SCREEN_HEIGHT * scale
        };
        DrawTexturePro(target.texture, sourceRec, destRec, (Vector2){0, 0}, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(target);
    UnloadGameFonts();
    if (g_eliraPortraitLoaded)
    {
        UnloadTexture(g_eliraPortrait);
    }
    UnloadRewardSprites();
    UnloadMenuCover();
    InvUnload();
    IafUnload();
    if (bgmLoaded)
    {
        UnloadMusicStream(ambientBgm);
    }
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
