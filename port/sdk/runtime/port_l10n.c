// port/sdk/runtime: localized UTF-8 strings for custom in-game UI (Start Menu Settings, Game Controls additions,
// Xbox Guide, and lobby invite prompts) across all 10 retail Halo 3 disc languages.
#include "port_l10n.h"
#include "port_config.h"
#include "menu_text.h"

extern PORT_MS_ABI unsigned int XTLGetLanguage(void);
extern PORT_MS_ABI unsigned int XGetLocale(void);

#define L10N_XC_ENGLISH    1u
#define L10N_XC_JAPANESE   2u
#define L10N_XC_GERMAN     3u
#define L10N_XC_FRENCH     4u
#define L10N_XC_SPANISH    5u
#define L10N_XC_ITALIAN    6u
#define L10N_XC_KOREAN     7u
#define L10N_XC_TCHINESE   8u
#define L10N_XC_PORTUGUESE 9u
#define L10N_XC_SCHINESE   10u
#define L10N_XC_POLISH     11u

// Maps an e_language index (0..11) to our 10-language table index.
static int e_lang_to_l10n(int e_lang)
{
    switch (e_lang) {
    case 0:  return PORT_L10N_EN;
    case 1:  return PORT_L10N_JA;
    case 2:  return PORT_L10N_DE;
    case 3:  return PORT_L10N_FR;
    case 4:  return PORT_L10N_ES;
    case 5:  return PORT_L10N_ES_MX;
    case 6:  return PORT_L10N_IT;
    case 7:  return PORT_L10N_KO;
    case 8:  return PORT_L10N_ZH_TW;
    case 9:  return PORT_L10N_ZH_TW;
    case 10: return PORT_L10N_PT;
    default: return PORT_L10N_EN;
    }
}

// Mirrors Bungie's get_e_language_from_xbox_language() + port_resolve_disc_language() fallback.
PORT_MS_ABI int port_l10n_language(void)
{
    const unsigned int xbox_lang = XTLGetLanguage();
    int e_lang = 0;
    switch (xbox_lang) {
    case L10N_XC_ENGLISH:    e_lang = 0; break;
    case L10N_XC_JAPANESE:   e_lang = 1; break;
    case L10N_XC_GERMAN:     e_lang = 2; break;
    case L10N_XC_FRENCH:     e_lang = 3; break;
    case L10N_XC_SPANISH: {
        // XC_LOCALE: 5 Canada, 6 Chile, 8 Colombia, 22 Mexico, 36 United States -> _language_mexican (5)
        const unsigned int loc = XGetLocale();
        e_lang = (loc == 5u || loc == 6u || loc == 8u || loc == 22u || loc == 36u) ? 5 : 4;
        break;
    }
    case L10N_XC_ITALIAN:    e_lang = 6; break;
    case L10N_XC_KOREAN:     e_lang = 7; break;
    case L10N_XC_TCHINESE:   e_lang = 8; break;
    case L10N_XC_SCHINESE:   e_lang = 9; break;
    case L10N_XC_PORTUGUESE: e_lang = 10; break;
    case L10N_XC_POLISH:     e_lang = 11; break;
    default:                 e_lang = 0; break;
    }
    const unsigned int avail = port_config_available_languages();
    if (avail != 0u && (avail & (1u << (unsigned int)e_lang)) == 0u) {
        if ((avail & 1u) != 0u) {
            e_lang = 0;
        } else if (e_lang == 9 && (avail & (1u << 8)) != 0u) {
            e_lang = 8;
        } else if (e_lang == 5 && (avail & (1u << 4)) != 0u) {
            e_lang = 4;
        } else if (e_lang == 4 && (avail & (1u << 5)) != 0u) {
            e_lang = 5;
        } else {
            for (int i = 0; i < 12; ++i) {
                if ((avail & (1u << (unsigned int)i)) != 0u) {
                    e_lang = i;
                    break;
                }
            }
        }
    }
    return e_lang_to_l10n(e_lang);
}

// Column order: [0]=EN, [1]=JA, [2]=DE, [3]=FR, [4]=ES, [5]=ES-MX, [6]=IT, [7]=KO, [8]=ZH-TW, [9]=PT
static const char *const k_l10n[PORT_L10N_STR_COUNT][PORT_L10N_LANG_COUNT] = {
    // ---- Shared values & common words ----
    [PORT_L10N_ON] = {
        "On", "オン", "Ein", "Activé", "Activado", "Activado", "Attivo", "켜기", "開啟", "Ligado"
    },
    [PORT_L10N_OFF] = {
        "Off", "オフ", "Aus", "Désactivé", "Desactivado", "Desactivado", "Disattivo", "끄기", "關閉", "Desligado"
    },
    [PORT_L10N_AUTO] = {
        "Auto", "自動", "Auto", "Auto", "Auto", "Auto", "Auto", "자동", "自動", "Auto"
    },
    [PORT_L10N_AUTO_DISPLAY] = {
        "Auto (Display)", "自動 (ディスプレイ)", "Auto (Anzeige)", "Auto (Écran)",
        "Auto (Pantalla)", "Auto (Pantalla)", "Auto (Schermo)", "자동 (디스플레이)", "自動 (顯示器)", "Auto (Tela)"
    },
    [PORT_L10N_AUTO_SYSTEM] = {
        "Auto (System)", "自動 (システム)", "Auto (System)", "Auto (Système)",
        "Auto (Sistema)", "Auto (Sistema)", "Auto (Sistema)", "자동 (시스템)", "自動 (系統)", "Auto (Sistema)"
    },
    [PORT_L10N_ORIGINAL] = {
        "Original", "オリジナル", "Original", "Original", "Original", "Original", "Originale", "원본", "原始", "Original"
    },
    [PORT_L10N_FULL] = {
        "Full", "フル", "Voll", "Complet", "Completo", "Completo", "Completo", "최대", "完整", "Completo"
    },
    [PORT_L10N_PERFORMANCE] = {
        "Performance", "パフォーマンス", "Leistung", "Performance",
        "Rendimiento", "Rendimiento", "Prestazioni", "성능", "效能", "Desempenho"
    },
    [PORT_L10N_UNAVAILABLE] = {
        "Unavailable", "利用不可", "Nicht verfügbar", "Indisponible",
        "No disponible", "No disponible", "Non disponibile", "사용 불가", "無法使用", "Indisponível"
    },
    [PORT_L10N_UNCAPPED] = {
        "Uncapped", "無制限", "Unbegrenzt", "Illimité",
        "Sin límite", "Sin límite", "Illimitato", "제한 없음", "無上限", "Sem limite"
    },
    [PORT_L10N_SYSTEM_DEFAULT] = {
        "System Default", "システム既定", "Systemstandard", "Défaut système",
        "Predeterminado", "Predeterminado", "Predefinito", "시스템 기본값", "系統預設", "Padrão do sistema"
    },
    [PORT_L10N_TEST_VOICE] = {
        "Test Voice", "テスト音声", "Testton", "Voix de test",
        "Voz de prueba", "Voz de prueba", "Voce di prova", "테스트 음성", "測試語音", "Voz de teste"
    },
    [PORT_L10N_MODERN] = {
        "Modern", "モダン", "Modern", "Moderne", "Moderno", "Moderno", "Moderno", "모던", "現代", "Moderno"
    },
    [PORT_L10N_CLASSIC] = {
        "Classic", "クラシック", "Klassisch", "Classique", "Clásico", "Clásico", "Classico", "클래식", "經典", "Clássico"
    },
    [PORT_L10N_HOLD] = {
        "Hold", "長押し", "Halten", "Maintenir", "Mantener", "Mantener", "Tieni premuto", "길게 누르기", "按住", "Segurar"
    },
    [PORT_L10N_TOGGLE] = {
        "Toggle", "切り替え", "Umschalten", "Basculer", "Alternar", "Alternar", "Attiva/Disattiva", "전환", "切換", "Alternar"
    },
    [PORT_L10N_RETAIL_TV] = {
        "Retail TV", "オリジナルTV", "Original-TV", "TV d'origine",
        "TV original", "TV original", "TV originale", "원본 TV", "原始電視", "TV original"
    },
    [PORT_L10N_SYMMETRIC] = {
        "Symmetric", "左右対称", "Symmetrisch", "Symétrique",
        "Simétrico", "Simétrico", "Simmetrico", "대칭", "對稱", "Simétrico"
    },
    [PORT_L10N_WINDOWED] = {
        "Windowed", "ウィンドウ", "Fenstermodus", "Fenêtré",
        "Ventana", "Ventana", "Finestra", "창 모드", "視窗", "Janela"
    },
    [PORT_L10N_BORDERLESS] = {
        "Borderless", "ボーダーレス", "Rahmenlos", "Sans bordure",
        "Sin bordes", "Sin bordes", "Senza bordi", "테두리 없음", "無邊框", "Sem bordas"
    },
    [PORT_L10N_FULLSCREEN] = {
        "Fullscreen", "フルスクリーン", "Vollbild", "Plein écran",
        "Pantalla completa", "Pantalla completa", "Schermo intero", "전체 화면", "全螢幕", "Tela cheia"
    },
    [PORT_L10N_ASPECT_21_9_ULTRAWIDE] = {
        "21:9 (Ultrawide)", "21:9 (ウルトラワイド)", "21:9 (Ultrawide)", "21:9 (Ultra-large)",
        "21:9 (Ultraancho)", "21:9 (Ultraancho)", "21:9 (Ultrawide)", "21:9 (울트라와이드)", "21:9 (超寬螢幕)", "21:9 (Ultrawide)"
    },
    [PORT_L10N_RES_ORIGINAL] = {
        "Original (1152x640)", "オリジナル (1152x640)", "Original (1152x640)", "Original (1152x640)",
        "Original (1152x640)", "Original (1152x640)", "Originale (1152x640)", "원본 (1152x640)", "原始 (1152x640)", "Original (1152x640)"
    },
    [PORT_L10N_RES_NATIVE_DISPLAY] = {
        "Native Display", "ネイティブ", "Nativ", "Écran natif",
        "Nativa", "Nativa", "Nativa", "기본 해상도", "原生解析度", "Tela nativa"
    },
    [PORT_L10N_RES_CUSTOM] = {
        "Custom", "カスタム", "Benutzerdef.", "Personnalisée",
        "Personalizada", "Personalizada", "Personalizzata", "사용자 지정", "自訂", "Personalizada"
    },
    [PORT_L10N_HIGH_2X] = {
        "High (2x)", "高 (2x)", "Hoch (2x)", "Élevé (2x)",
        "Alto (2x)", "Alto (2x)", "Alto (2x)", "높음 (2x)", "高 (2x)", "Alto (2x)"
    },
    [PORT_L10N_ULTRA_4X] = {
        "Ultra (4x)", "ウルトラ (4x)", "Ultra (4x)", "Ultra (4x)",
        "Ultra (4x)", "Ultra (4x)", "Ultra (4x)", "울트라 (4x)", "超高 (4x)", "Ultra (4x)"
    },
    [PORT_L10N_SHADOW_ORIGINAL] = {
        "Original (512)", "オリジナル (512)", "Original (512)", "Original (512)",
        "Original (512)", "Original (512)", "Originale (512)", "원본 (512)", "原始 (512)", "Original (512)"
    },
    [PORT_L10N_SHADOW_HIGH] = {
        "High (1024)", "高 (1024)", "Hoch (1024)", "Élevée (1024)",
        "Alta (1024)", "Alta (1024)", "Alta (1024)", "높음 (1024)", "高 (1024)", "Alta (1024)"
    },
    [PORT_L10N_SHADOW_ULTRA] = {
        "Ultra (2048)", "ウルトラ (2048)", "Ultra (2048)", "Ultra (2048)",
        "Ultra (2048)", "Ultra (2048)", "Ultra (2048)", "울트라 (2048)", "超高 (2048)", "Ultra (2048)"
    },

    // ---- Language names ----
    [PORT_L10N_LANG_EN] = {
        "English", "英語 (English)", "Englisch", "Anglais",
        "Inglés", "Inglés", "Inglese", "영어 (English)", "英文 (English)", "Inglês"
    },
    [PORT_L10N_LANG_FR] = {
        "French", "フランス語", "Französisch", "Français",
        "Francés", "Francés", "Francese", "프랑스어", "法文", "Francês"
    },
    [PORT_L10N_LANG_DE] = {
        "German", "ドイツ語", "Deutsch", "Allemand",
        "Alemán", "Alemán", "Tedesco", "독일어", "德文", "Alemão"
    },
    [PORT_L10N_LANG_ES] = {
        "Spanish", "スペイン語", "Spanisch", "Espagnol",
        "Español", "Español (España)", "Spagnolo", "스페인어", "西班牙文", "Espanhol"
    },
    [PORT_L10N_LANG_ES_MX] = {
        "Spanish (MX)", "スペイン語 (MX)", "Spanisch (MX)", "Espagnol (MX)",
        "Español (MX)", "Español (MX)", "Spagnolo (MX)", "스페인어 (MX)", "西班牙文 (MX)", "Espanhol (MX)"
    },
    [PORT_L10N_LANG_IT] = {
        "Italian", "イタリア語", "Italienisch", "Italien",
        "Italiano", "Italiano", "Italiano", "이탈리아어", "義大利文", "Italiano"
    },
    [PORT_L10N_LANG_PT] = {
        "Portuguese", "ポルトガル語", "Portugiesisch", "Portugais",
        "Portugués", "Portugués", "Portoghese", "포르투갈어", "葡萄牙文", "Português"
    },
    [PORT_L10N_LANG_JA] = {
        "Japanese", "日本語", "Japanisch", "Japonais",
        "Japonés", "Japonés", "Giapponese", "일본어", "日文", "Japonês"
    },
    [PORT_L10N_LANG_KO] = {
        "Korean", "韓国語", "Koreanisch", "Coréen",
        "Coreano", "Coreano", "Coreano", "한국어", "韓文", "Coreano"
    },
    [PORT_L10N_LANG_ZH_TW] = {
        "Chinese (Trad.)", "中国語 (繁体字)", "Chinesisch (Trad.)", "Chinois (trad.)",
        "Chino (trad.)", "Chino (trad.)", "Cinese (trad.)", "중국어 (번체)", "繁體中文", "Chinês (trad.)"
    },
    [PORT_L10N_LANG_ZH_CN] = {
        "Chinese (Simp.)", "中国語 (簡体字)", "Chinesisch (Vereinf.)", "Chinois (simp.)",
        "Chino (simp.)", "Chino (simp.)", "Cinese (semp.)", "중국어 (간체)", "簡體中文", "Chinês (simp.)"
    },
    [PORT_L10N_LANG_PL] = {
        "Polish", "ポーランド語", "Polnisch", "Polonais",
        "Polaco", "Polaco", "Polacco", "폴란드어", "波蘭文", "Polonês"
    },

    // ---- Start Menu -> Settings categories ----
    [PORT_L10N_CAT_DISPLAY] = {
        "Display", "ディスプレイ", "Anzeige", "Affichage",
        "Pantalla", "Pantalla", "Schermo", "디스플레이", "顯示", "Tela"
    },
    [PORT_L10N_CAT_DISPLAY_HINT] = {
        "Window mode, output resolution and frame pacing.",
        "ウィンドウモード、出力解像度、フレームレートを設定します。",
        "Fenstermodus, Ausgabeauflösung und Bildrate.",
        "Mode fenêtré, résolution de sortie et cadence d'images.",
        "Modo de ventana, resolución de salida y ritmo de fotogramas.",
        "Modo de ventana, resolución de salida y cuadros por segundo.",
        "Modalità finestra, risoluzione di uscita e gestione dei fotogrammi.",
        "창 모드, 출력 해상도 및 프레임 속도를 설정합니다.",
        "視窗模式、輸出解析度與畫面張數設定。",
        "Modo de janela, resolução de saída e controle de quadros."
    },
    [PORT_L10N_CAT_GRAPHICS] = {
        "Graphics", "グラフィック", "Grafik", "Graphismes",
        "Gráficos", "Gráficos", "Grafica", "그래픽", "圖形", "Gráficos"
    },
    [PORT_L10N_CAT_GRAPHICS_HINT] = {
        "Image quality, draw distance and split-screen detail.",
        "画質、描画距離、画面分割時のディテールを設定します。",
        "Bildqualität, Sichtweite und Splitscreen-Details.",
        "Qualité d'image, distance d'affichage et détails en écran partagé.",
        "Calidad de imagen, distancia de dibujado y detalle en pantalla dividida.",
        "Calidad de imagen, distancia de dibujado y detalle en pantalla dividida.",
        "Qualità dell'immagine, distanza visiva e dettagli in schermo condiviso.",
        "화질, 렌더링 거리 및 화면 분할 세부 묘사를 설정합니다.",
        "畫質、繪製距離與分割畫面細節設定。",
        "Qualidade de imagem, distância de renderização e detalhes em tela dividida."
    },
    [PORT_L10N_CAT_GENERAL] = {
        "General", "一般", "Allgemein", "Général",
        "General", "General", "Generale", "일반", "一般", "Geral"
    },
    [PORT_L10N_CAT_GENERAL_HINT] = {
        "Language, gameplay and split-screen HUD options.",
        "言語、ゲームプレイ、画面分割HUDのオプションを設定します。",
        "Sprache, Gameplay und Splitscreen-HUD-Optionen.",
        "Langue, jouabilité et options du HUD en écran partagé.",
        "Idioma, jugabilidad y opciones del HUD en pantalla dividida.",
        "Idioma, jugabilidad y opciones del HUD en pantalla dividida.",
        "Lingua, gioco e opzioni HUD per lo schermo condiviso.",
        "언어, 게임플레이 및 화면 분할 HUD 옵션을 설정합니다.",
        "語言、遊戲玩法與分割畫面介面選項。",
        "Idioma, jogabilidade e opções do HUD em tela dividida."
    },
    [PORT_L10N_CAT_AUDIO_NETWORK] = {
        "Audio & Network", "オーディオとネットワーク", "Audio & Netzwerk", "Audio et réseau",
        "Audio y red", "Audio y red", "Audio e rete", "오디오 및 네트워크", "音訊與網路", "Áudio e rede"
    },
    [PORT_L10N_CAT_AUDIO_NETWORK_HINT] = {
        "Voice chat and multiplayer connectivity.",
        "ボイスチャットとマルチプレイヤー接続を設定します。",
        "Sprachchat und Multiplayer-Verbindung.",
        "Chat vocal et connectivité multijoueur.",
        "Chat de voz y conectividad multijugador.",
        "Chat de voz y conectividad multijugador.",
        "Chat vocale e connettività multigiocatore.",
        "음성 채팅 및 멀티플레이어 연결을 설정합니다.",
        "語音聊天與多人遊戲連線設定。",
        "Bate-papo por voz e conectividade multijogador."
    },
    [PORT_L10N_CAT_KBM] = {
        "Mouse & Keyboard", "マウスとキーボード", "Maus & Tastatur", "Souris et clavier",
        "Ratón y teclado", "Mouse y teclado", "Mouse e tastiera", "마우스 및 키보드", "滑鼠與鍵盤", "Mouse e teclado"
    },
    [PORT_L10N_CAT_KBM_HINT] = {
        "Mouse look, crouch behavior and key bindings.",
        "マウス視点、しゃがみ動作、キー割り当てを設定します。",
        "Maussteuerung, Ducken-Verhalten und Tastenbelegung.",
        "Visée à la souris, comportement accroupi et touches.",
        "Vista con ratón, comportamiento al agacharse y teclas.",
        "Vista con mouse, comportamiento al agacharse y teclas.",
        "Visuale con mouse, comportamento accovacciato e comandi.",
        "마우스 시점, 앉기 방식 및 키 설정을 변경합니다.",
        "滑鼠視角、蹲伏模式與按鍵設定。",
        "Câmera do mouse, modo de agachar e atalhos de teclas."
    },
    [PORT_L10N_RESET_PC_DEFAULTS] = {
        "Reset PC Defaults", "PC設定をリセット", "PC-Standard zurücksetzen", "Réinitialiser options PC",
        "Restablecer ajustes PC", "Restablecer ajustes PC", "Ripristina predefiniti PC", "PC 기본값 초기화", "重設 PC 預設值", "Redefinir padrões PC"
    },
    [PORT_L10N_RESET_PC_DEFAULTS_HINT] = {
        "Restore PC options to their defaults. Keyboard & Mouse has its own preset-aware reset.",
        "PCオプションを既定値に戻します。マウスとキーボードには専用のリセットがあります。",
        "Setzt PC-Optionen auf Standard zurück. Maus & Tastatur hat ein eigenes Zurücksetzen.",
        "Restaure les options PC par défaut. Souris et clavier dispose de sa propre réinitialisation.",
        "Restaura las opciones de PC por defecto. Ratón y teclado tiene su propio restablecimiento.",
        "Restaura las opciones de PC por defecto. Mouse y teclado tiene su propio restablecimiento.",
        "Ripristina le opzioni PC predefinite. Mouse e tastiera ha un ripristino separato.",
        "PC 옵션을 기본값으로 복원합니다. 마우스 및 키보드는 별도 초기화가 있습니다.",
        "將 PC 選項還原為預設值。滑鼠與鍵盤另有專屬重設項目。",
        "Restaura as opções de PC para o padrão. Mouse e teclado tem sua própria redefinição."
    },
    [PORT_L10N_PC_DEFAULTS_RESTORED] = {
        "PC defaults restored. Keyboard & Mouse has its own reset.",
        "PCの既定値を復元しました。マウスとキーボードには専用のリセットがあります。",
        "PC-Standard wiederhergestellt. Maus & Tastatur hat ein eigenes Zurücksetzen.",
        "Options PC par défaut restaurées. Souris et clavier dispose de sa propre réinitialisation.",
        "Ajustes de PC restaurados. Ratón y teclado tiene su propio restablecimiento.",
        "Ajustes de PC restaurados. Mouse y teclado tiene su propio restablecimiento.",
        "Predefiniti PC ripristinati. Mouse e tastiera ha un ripristino separato.",
        "PC 기본값이 복원되었습니다. 마우스 및 키보드는 별도 초기화가 있습니다.",
        "已還原 PC 預設值。滑鼠與鍵盤另有專屬重設項目。",
        "Padrões de PC restaurados. Mouse e teclado tem sua própria redefinição."
    },

    // ---- Game Controls additions ----
    [PORT_L10N_CONTROLLER_RUMBLE] = {
        "Controller Rumble", "コントローラー振動", "Controller-Vibration", "Vibration manette",
        "Vibración del mando", "Vibración del control", "Vibrazione controller", "컨트롤러 진동", "控制器震動", "Vibração do controle"
    },
    [PORT_L10N_CONTROLLER_RUMBLE_HINT] = {
        "Enables or disables vibration on all connected controllers.",
        "接続中の全コントローラーの振動を有効または無効にします。",
        "Aktiviert oder deaktiviert Vibration bei allen verbundenen Controllern.",
        "Active ou désactive les vibrations sur toutes les manettes connectées.",
        "Activa o desactiva la vibración en todos los mandos conectados.",
        "Activa o desactiva la vibración en todos los controles conectados.",
        "Attiva o disattiva la vibrazione su tutti i controller connessi.",
        "연결된 모든 컨트롤러의 진동을 켜거나 끕니다.",
        "開啟或關閉所有已連接控制器的震動功能。",
        "Ativa ou desativa a vibração em todos os controles conectados."
    },
    [PORT_L10N_CONTROLLER_RUMBLE_LOCKED] = {
        "Enables or disables vibration on all connected controllers. Locked by HALO3_CONTROLLER_RUMBLE.",
        "接続中の全コントローラーの振動を切り替えます。HALO3_CONTROLLER_RUMBLE で固定中。",
        "Aktiviert oder deaktiviert Controller-Vibration. Durch HALO3_CONTROLLER_RUMBLE gesperrt.",
        "Active ou désactive les vibrations des manettes. Verrouillé par HALO3_CONTROLLER_RUMBLE.",
        "Activa o desactiva la vibración de los mandos. Bloqueado por HALO3_CONTROLLER_RUMBLE.",
        "Activa o desactiva la vibración de los controles. Bloqueado por HALO3_CONTROLLER_RUMBLE.",
        "Attiva o disattiva la vibrazione dei controller. Bloccato da HALO3_CONTROLLER_RUMBLE.",
        "연결된 컨트롤러의 진동을 켜거나 끕니다. HALO3_CONTROLLER_RUMBLE로 잠겨 있습니다.",
        "開啟或關閉控制器震動。已由 HALO3_CONTROLLER_RUMBLE 鎖定。",
        "Ativa ou desativa a vibração dos controles. Bloqueado por HALO3_CONTROLLER_RUMBLE."
    },

    // ---- Display settings ----
    [PORT_L10N_SET_WINDOW_MODE] = {
        "Window Mode", "ウィンドウモード", "Fenstermodus", "Mode d'affichage",
        "Modo de ventana", "Modo de ventana", "Modalità finestra", "창 모드", "視窗模式", "Modo de janela"
    },
    [PORT_L10N_SET_WINDOW_MODE_ABOUT] = {
        "Windowed, borderless (no frame, over the work area) or fullscreen.",
        "ウィンドウ、ボーダーレス (枠なし)、フルスクリーンから選択します。",
        "Fenster, rahmenlos (ohne Rahmen im Arbeitsbereich) oder Vollbild.",
        "Fenêtré, sans bordure (sans cadre sur le bureau) ou plein écran.",
        "Ventana, sin bordes (sin marco sobre el área de trabajo) o pantalla completa.",
        "Ventana, sin bordes (sin marco sobre el área de trabajo) o pantalla completa.",
        "Finestra, senza bordi (senza cornice sull'area di lavoro) o schermo intero.",
        "창 모드, 테두리 없음(프레임 없이 화면 채움) 또는 전체 화면을 선택합니다.",
        "選擇視窗、無邊框 (無外框填滿工作區) 或全螢幕模式。",
        "Janela, sem bordas (sem moldura na área de trabalho) ou tela cheia."
    },
    [PORT_L10N_SET_ASPECT_RATIO] = {
        "Aspect Ratio", "アスペクト比", "Seitenverhältnis", "Format d'image",
        "Relación de aspecto", "Relación de aspecto", "Proporzioni", "화면 비율", "長寬比", "Proporção de tela"
    },
    [PORT_L10N_SET_ASPECT_RATIO_ABOUT] = {
        "Auto matches your display, or choose 16:9, 16:10 or 21:9 ultrawide.",
        "自動はディスプレイに合わせます。16:9、16:10、21:9 ウルトラワイドも選択できます。",
        "Auto passt sich dem Bildschirm an, oder wähle 16:9, 16:10 oder 21:9 Ultrawide.",
        "Auto s'adapte à votre écran, ou choisissez 16:9, 16:10 ou 21:9 ultra-large.",
        "Auto se ajusta a tu pantalla, o elige 16:9, 16:10 o 21:9 ultraancho.",
        "Auto se ajusta a tu pantalla, o elige 16:9, 16:10 o 21:9 ultraancho.",
        "Auto si adatta allo schermo, oppure scegli 16:9, 16:10 o 21:9 ultrawide.",
        "자동은 디스플레이에 맞추며 16:9, 16:10 또는 21:9 울트라와이드를 선택할 수 있습니다.",
        "自動配合您的顯示器，或選擇 16:9、16:10 或 21:9 超寬螢幕。",
        "Auto combina com sua tela, ou escolha 16:9, 16:10 ou 21:9 ultrawide."
    },
    [PORT_L10N_SET_RESOLUTION] = {
        "Resolution", "解像度", "Auflösung", "Résolution",
        "Resolución", "Resolución", "Risoluzione", "해상도", "解析度", "Resolução"
    },
    [PORT_L10N_SET_RESOLUTION_ABOUT] = {
        "The size the game renders at. Presets follow the chosen aspect ratio.",
        "ゲームの描画サイズです。プリセットは選択したアスペクト比に従います。",
        "Die Render-Auflösung des Spiels. Vorlagen folgen dem gewählten Seitenverhältnis.",
        "Taille de rendu du jeu. Les préréglages suivent le format d'image choisi.",
        "Tamaño al que renderiza el juego. Los valores siguen la relación de aspecto.",
        "Tamaño al que renderiza el juego. Los valores siguen la relación de aspecto.",
        "Dimensione di rendering del gioco. I preset seguono le proporzioni scelte.",
        "게임이 렌더링되는 크기입니다. 프리셋은 선택한 화면 비율을 따릅니다.",
        "遊戲算圖解析度。預設值會依所選長寬比調整。",
        "Tamanho de renderização do jogo. Os valores seguem a proporção escolhida."
    },
    [PORT_L10N_SET_FPS_CAP] = {
        "FPS Cap", "FPS上限", "FPS-Limit", "Limite de FPS",
        "Límite de FPS", "Límite de FPS", "Limite FPS", "FPS 제한", "FPS 上限", "Limite de FPS"
    },
    [PORT_L10N_SET_FPS_CAP_ABOUT] = {
        "Frames a second. Above 30 the frames between the game's ticks are blended.",
        "1秒あたりのフレーム数です。30を超えるとティック間が補間されます。",
        "Bilder pro Sekunde. Über 30 werden Zwischenbilder interpoliert.",
        "Images par seconde. Au-delà de 30, les images entre les ticks sont interpolées.",
        "Fotogramas por segundo. Por encima de 30 se interpolan los fotogramas intermedios.",
        "Cuadros por segundo. Por encima de 30 se interpolan los cuadros intermedios.",
        "Fotogrammi al secondo. Oltre 30 i fotogrammi intermedi vengono interpolati.",
        "초당 프레임 수입니다. 30을 초과하면 게임 틱 사이 프레임이 보간됩니다.",
        "每秒畫面張數。超過 30 時會在遊戲更新間隔進行補幀。",
        "Quadros por segundo. Acima de 30, os quadros entre os ciclos do jogo são interpolados."
    },
    [PORT_L10N_SET_VSYNC] = {
        "VSync", "垂直同期", "VSync", "Synchronisation verticale",
        "VSync", "VSync", "VSync", "수직 동기화", "垂直同步", "VSync"
    },
    [PORT_L10N_SET_VSYNC_ABOUT] = {
        "Waits for the display's refresh. Auto: on at 30 FPS, off above.",
        "画面のリフレッシュを待ちます。自動: 30 FPSでオン、それ以上でオフ。",
        "Wartet auf die Bildwiederholung. Auto: bei 30 FPS ein, darüber aus.",
        "Attend le rafraîchissement de l'écran. Auto : activée à 30 FPS, désactivée au-delà.",
        "Espera el refresco de la pantalla. Auto: activado a 30 FPS, desactivado por encima.",
        "Espera el refresco de la pantalla. Auto: activado a 30 FPS, desactivado arriba.",
        "Attende l'aggiornamento dello schermo. Auto: attivo a 30 FPS, disattivo oltre.",
        "화면 주사율에 맞춥니다. 자동: 30 FPS에서 켜짐, 그 이상에서는 꺼짐.",
        "等待顯示器更新。自動：30 FPS 時開啟，高於 30 FPS 時關閉。",
        "Aguarda a atualização da tela. Auto: ligado a 30 FPS, desligado acima."
    },

    // ---- Graphics settings ----
    [PORT_L10N_SET_HD_ASSETS] = {
        "HD Assets", "HDアセット", "HD-Assets", "Ressources HD",
        "Recursos HD", "Recursos HD", "Risorse HD", "HD 에셋", "高畫質素材", "Recursos em HD"
    },
    [PORT_L10N_SET_HD_ASSETS_ABOUT] = {
        "Use high-resolution fonts, menu logos, and map icons when available.",
        "利用可能な場合、高解像度のフォント、メニューロゴ、マップアイコンを使用します。",
        "Verwendet hochauflösende Schriften, Menülogos und Kartensymbole, sofern verfügbar.",
        "Utilise des polices, logos de menu et icônes de carte haute résolution si disponibles.",
        "Usa fuentes, logotipos de menú e iconos de mapa en alta resolución si están disponibles.",
        "Usa fuentes, logotipos de menú e íconos de mapa en alta resolución si están disponibles.",
        "Usa caratteri, loghi di menu e icone mappa ad alta risoluzione se disponibili.",
        "사용 가능한 경우 고해상도 글꼴, 메뉴 로고 및 지도 아이콘을 사용합니다.",
        "在可用時使用高解析度字型、選單標誌與地圖圖示。",
        "Usa fontes, logotipos de menu e ícones de mapa em alta resolução quando disponíveis."
    },
    [PORT_L10N_SET_DRAW_DISTANCE] = {
        "Draw Distance", "描画距離", "Sichtweite", "Distance d'affichage",
        "Distancia de dibujado", "Distancia de dibujado", "Distanza visiva", "렌더링 거리", "繪製距離", "Distância de render."
    },
    [PORT_L10N_SET_DRAW_DISTANCE_ABOUT] = {
        "Extends object and decorator visibility and keeps higher object detail farther away.",
        "オブジェクトや装飾の視認距離を延ばし、遠方でも高い詳細度を維持します。",
        "Erhöht die Sichtweite von Objekten und Dekorationen mit höherem Detailgrad.",
        "Augmente la visibilité des objets et décors et conserve plus de détails au loin.",
        "Amplía la visibilidad de objetos y decoraciones y mantiene mayor detalle a distancia.",
        "Amplía la visibilidad de objetos y decoraciones y mantiene mayor detalle a distancia.",
        "Estende la visibilità di oggetti e decorazioni mantenendo dettagli più alti da lontano.",
        "오브젝트 및 장식 가시거리를 늘리고 먼 거리에서도 높은 세부 묘사를 유지합니다.",
        "延伸物件與裝飾的可見距離，並在遠處保留較高物件細節。",
        "Amplia a visibilidade de objetos e decorações, mantendo mais detalhes à distância."
    },
    [PORT_L10N_SET_ANISOTROPY] = {
        "Anisotropic Filtering", "異方性フィルタリング", "Anisotrope Filterung", "Filtrage anisotrope",
        "Filtrado anisotrópico", "Filtrado anisotrópico", "Filtro anisotropico", "이방성 필터링", "非等向性過濾", "Filtro anisotrópico"
    },
    [PORT_L10N_SET_ANISOTROPY_ABOUT] = {
        "Sharpens textures viewed at oblique angles.",
        "斜めから見たテクスチャを鮮明にします。",
        "Schärft Texturen aus schrägen Blickwinkeln.",
        "Améliore la netteté des textures vues sous un angle oblique.",
        "Mejora la nitidez de las texturas vistas en ángulos oblicuos.",
        "Mejora la nitidez de las texturas vistas en ángulos oblicuos.",
        "Rende più nitide le texture viste da angolazioni oblique.",
        "비스듬한 각도에서 보이는 텍스처를 선명하게 합니다.",
        "讓斜角觀看的材質更加清晰銳利。",
        "Deixa as texturas vistas em ângulos oblíquos mais nítidas."
    },
    [PORT_L10N_SET_ANTIALIASING] = {
        "Anti-Aliasing", "アンチエイリアス", "Kantenglättung", "Anticrénelage",
        "Suavizado de bordes", "Antialiasing", "Antialiasing", "안티앨리어싱", "反鋸齒", "Antisserrilhamento"
    },
    [PORT_L10N_SET_ANTIALIASING_ABOUT] = {
        "Smooths jagged 3D edges before the HUD and text are drawn.",
        "HUDやテキスト描画前に3Dのギザギザした輪郭を滑らかにします。",
        "Glättet ausgefranste 3D-Kanten vor dem Zeichnen von HUD und Text.",
        "Lisse les bords 3D crénelés avant l'affichage du HUD et du texte.",
        "Suaviza los bordes 3D dentados antes de dibujar el HUD y el texto.",
        "Suaviza los bordes 3D dentados antes de dibujar el HUD y el texto.",
        "Ammorbidisce i bordi 3D seghettati prima di disegnare HUD e testo.",
        "HUD와 텍스트가 그려지기 전에 계단 현상이 있는 3D 가장자리를 부드럽게 합니다.",
        "在繪製介面與文字前平滑化鋸齒狀的 3D 邊緣。",
        "Suaviza bordas 3D serrilhadas antes de desenhar o HUD e o texto."
    },
    [PORT_L10N_SET_SHADOW_RES] = {
        "Shadow Resolution", "影の解像度", "Schattenauflösung", "Résolution des ombres",
        "Resolución de sombras", "Resolución de sombras", "Risoluzione ombre", "그림자 해상도", "陰影解析度", "Resolução de sombras"
    },
    [PORT_L10N_SET_SHADOW_RES_ABOUT] = {
        "Increases dynamic shadow map resolution.",
        "動的シャドウマップの解像度を上げます。",
        "Erhöht die Auflösung dynamischer Schattenkarten.",
        "Augmente la résolution des cartes d'ombres dynamiques.",
        "Aumenta la resolución de los mapas de sombras dinámicas.",
        "Aumenta la resolución de los mapas de sombras dinámicas.",
        "Aumenta la risoluzione delle mappe d'ombra dinamiche.",
        "동적 그림자 맵의 해상도를 높입니다.",
        "提高動態陰影貼圖的解析度。",
        "Aumenta a resolução dos mapas de sombras dinâmicas."
    },
    [PORT_L10N_SET_SPLITSCREEN_QUALITY] = {
        "Split-Screen Quality", "画面分割の画質", "Splitscreen-Qualität", "Qualité écran partagé",
        "Calidad pantalla dividida", "Calidad pantalla dividida", "Qualità schermo condiviso", "화면 분할 품질", "分割畫面畫質", "Qualid. tela dividida"
    },
    [PORT_L10N_SET_SPLITSCREEN_QUALITY_ABOUT] = {
        "Keeps full single-player graphics detail in split-screen instead of console reductions.",
        "画面分割時でもコンソール版の削減を行わず、シングルプレイと同等の画質を維持します。",
        "Behält im Splitscreen volle Einzelspieler-Grafikdetails statt Konsolen-Reduktionen bei.",
        "Conserve les détails graphiques complets en écran partagé sans réductions console.",
        "Mantiene el detalle gráfico completo en pantalla dividida sin reducciones de consola.",
        "Mantiene el detalle gráfico completo en pantalla dividida sin reducciones de consola.",
        "Mantiene i dettagli grafici completi in schermo condiviso senza riduzioni da console.",
        "화면 분할에서도 콘솔 축소 없이 싱글플레이어와 동일한 그래픽 세부 묘사를 유지합니다.",
        "在分割畫面中保留完整單人圖形細節，不套用主機降階。",
        "Mantém os detalhes gráficos completos na tela dividida sem reduções do console."
    },
    [PORT_L10N_SET_SHADER_PACK] = {
        "Shader Pack", "シェーダーパック", "Shader-Paket", "Pack de shaders",
        "Paquete de shaders", "Paquete de shaders", "Pacchetto shader", "셰이더 팩", "著色器套件", "Pacote de shaders"
    },
    [PORT_L10N_SET_SHADER_PACK_ABOUT] = {
        "Switch live between Original and Performance shaders (also F10).",
        "オリジナルとパフォーマンスのシェーダーをリアルタイムで切り替えます (F10でも可)。",
        "Wechselt live zwischen Original- und Leistungs-Shadern (auch F10).",
        "Bascule en direct entre les shaders Original et Performance (aussi F10).",
        "Cambia al instante entre shaders Original y Rendimiento (también F10).",
        "Cambia al instante entre shaders Original y Rendimiento (también F10).",
        "Passa dal vivo tra shader Originale e Prestazioni (anche F10).",
        "원본 및 성능 셰이더 간을 실시간으로 전환합니다 (F10으로도 가능).",
        "即時切換原始與效能著色器 (亦可按 F10)。",
        "Alterna ao vivo entre shaders Original e Desempenho (também F10)."
    },
    [PORT_L10N_SET_SHADER_PACK_NEED_BOTH] = {
        "Install both Original and Performance shader packs to switch during play.",
        "プレイ中に切り替えるには、オリジナルとパフォーマンスの両方のシェーダーパックが必要です。",
        "Installiere Original- und Leistungs-Shader-Pakete, um im Spiel zu wechseln.",
        "Installez les packs de shaders Original et Performance pour basculer en jeu.",
        "Instala ambos paquetes de shaders (Original y Rendimiento) para cambiar en partida.",
        "Instala ambos paquetes de shaders (Original y Rendimiento) para cambiar en partida.",
        "Installa entrambi i pacchetti shader Originale e Prestazioni per cambiare in gioco.",
        "플레이 중 전환하려면 원본 및 성능 셰이더 팩을 모두 설치하세요.",
        "請同時安裝原始與效能著色器套件以在遊玩時切換。",
        "Instale os pacotes de shaders Original e Desempenho para alternar durante o jogo."
    },
    [PORT_L10N_SET_SHADER_PACK_NEED_VULKAN] = {
        "Live shader-pack switching requires the Vulkan renderer.",
        "シェーダーパックのリアルタイム切り替えにはVulkanレンダラーが必要です。",
        "Der Live-Wechsel des Shader-Pakets erfordert den Vulkan-Renderer.",
        "Le changement de pack de shaders en direct nécessite le moteur Vulkan.",
        "El cambio de paquete de shaders al instante requiere el renderizador Vulkan.",
        "El cambio de paquete de shaders al instante requiere el renderizador Vulkan.",
        "Il cambio dal vivo del pacchetto shader richiede il renderer Vulkan.",
        "실시간 셰이더 팩 전환에는 Vulkan 렌더러가 필요합니다.",
        "即時切換著色器套件需要 Vulkan 算圖引擎。",
        "A troca ao vivo de pacote de shaders requer o renderizador Vulkan."
    },

    // ---- General settings ----
    [PORT_L10N_SET_SPLITSCREEN_HUD] = {
        "Split-Screen HUD Margins", "画面分割HUD余白", "Splitscreen-HUD-Ränder", "Marges HUD écran partagé",
        "Márgenes HUD dividida", "Márgenes HUD dividida", "Margini HUD condiviso", "화면 분할 HUD 여백", "分割畫面 HUD 邊界", "Margens HUD dividida"
    },
    [PORT_L10N_SET_SPLITSCREEN_HUD_ABOUT] = {
        "Symmetric gives each player equal margins. Retail TV uses the outer edges of the display.",
        "左右対称は各プレイヤーに均等な余白を配分します。オリジナルTVは画面外縁を使用します。",
        "Symmetrisch gibt jedem Spieler gleiche Ränder. Original-TV nutzt die äußeren Bildschirmränder.",
        "Symétrique donne des marges égales à chaque joueur. TV d'origine utilise les bords externes.",
        "Simétrico da márgenes iguales a cada jugador. TV original usa los bordes externos de la pantalla.",
        "Simétrico da márgenes iguales a cada jugador. TV original usa los bordes externos de la pantalla.",
        "Simmetrico assegna margini uguali a ogni giocatore. TV originale usa i bordi esterni dello schermo.",
        "대칭은 각 플레이어에게 동일한 여백을 줍니다. 원본 TV는 화면 바깥쪽 가장자리를 사용합니다.",
        "對稱模式為每位玩家提供相等邊界；原始電視則使用顯示器外緣。",
        "Simétrico dá margens iguais a cada jogador. TV original usa as bordas externas da tela."
    },
    [PORT_L10N_SET_COOP_4P] = {
        "4-Player Campaign Co-op", "4人キャンペーン協力", "4-Spieler-Kampagnen-Koop", "Coop campagne 4 joueurs",
        "Coop. campaña 4 jugadores", "Coop. campaña 4 jugadores", "Co-op campagna 4 giocatori", "4인 캠페인 협동", "4 人戰役合作", "Coop. campanha 4 jog."
    },
    [PORT_L10N_SET_COOP_4P_ABOUT] = {
        "Allows up to 4 players in local and System Link campaign co-op.",
        "ローカルおよびシステムリンクのキャンペーン協力プレイで最大4人まで参加できます。",
        "Erlaubt bis zu 4 Spieler im lokalen und System-Link-Kampagnen-Koop.",
        "Autorise jusqu'à 4 joueurs en campagne coop locale et Liaison multiconsole.",
        "Permite hasta 4 jugadores en campaña cooperativa local y por Interconexión.",
        "Permite hasta 4 jugadores en campaña cooperativa local y por Interconexión.",
        "Consente fino a 4 giocatori in campagna co-op locale e System Link.",
        "로컬 및 시스템 연결 캠페인 협동 모드에서 최대 4명까지 플레이할 수 있습니다.",
        "允許本機與系統連線戰役合作模式最多 4 位玩家參與。",
        "Permite até 4 jogadores na campanha cooperativa local e via Conexão Xbox."
    },
    [PORT_L10N_SET_LANGUAGE] = {
        "Language", "言語", "Sprache", "Langue",
        "Idioma", "Idioma", "Lingua", "언어", "語言", "Idioma"
    },
    [PORT_L10N_SET_LANGUAGE_ABOUT] = {
        "Game text and multiplayer announcer language from this disc (defaults to English if unavailable).",
        "このディスクのゲームテキストとマルチプレイヤー音声の言語 (未収録の場合は英語)。",
        "Sprache für Spieltexte und Multiplayer-Ansager von dieser Disc (sonst Englisch).",
        "Langue des textes et de l'annonceur multijoueur de ce disque (anglais par défaut).",
        "Idioma del texto y locutor multijugador de este disco (inglés si no está disponible).",
        "Idioma del texto y narrador multijugador de este disco (inglés si no está disponible).",
        "Lingua dei testi e dell'annunciatore multigiocatore del disco (inglese se assente).",
        "이 디스크의 게임 텍스트 및 멀티플레이어 아나운서 언어 (미지원 시 영어 기본값).",
        "此光碟的遊戲文字與多人遊戲播報語言 (若無則預設為英文)。",
        "Idioma do texto e narrador multijogador deste disco (inglês se indisponível)."
    },
    [PORT_L10N_SET_FOV] = {
        "Field of View", "視野角", "Sichtfeld", "Champ de vision",
        "Campo de visión", "Campo de visión", "Campo visivo", "시야각", "視野", "Campo de visão"
    },
    [PORT_L10N_SET_FOV_ABOUT] = {
        "The view's width: 80 to 120 degrees across at 16:9. Original is the game's own; wider screens widen it alike.",
        "視野の広さ: 16:9で80〜120度。オリジナルはゲーム本来の視野で、ワイド画面では同じ比率で広がります。",
        "Die Breite der Sicht: 80 bis 120 Grad bei 16:9. Original ist die eigene Sicht des Spiels; breitere Bildschirme erweitern sie gleichermaßen.",
        "La largeur de la vue: 80 à 120 degrés en 16:9. Original est la vue du jeu; les écrans plus larges l'élargissent de même.",
        "La anchura de la vista: 80 a 120 grados en 16:9. Original es la del juego; las pantallas más anchas la amplían igual.",
        "La anchura de la vista: 80 a 120 grados en 16:9. Original es la del juego; las pantallas más anchas la amplían igual.",
        "L'ampiezza della visuale: da 80 a 120 gradi in 16:9. Originale è quella del gioco; gli schermi più larghi la allargano allo stesso modo.",
        "시야의 너비: 16:9에서 80~120도. 원본은 게임 자체의 시야이며, 더 넓은 화면에서는 같은 비율로 넓어집니다.",
        "視野寬度：16:9 下為 80 至 120 度。原始為遊戲原本的視野；較寬的螢幕會依比例加寬。",
        "A largura da visão: 80 a 120 graus em 16:9. Original é a do jogo; telas mais largas a ampliam igualmente."
    },
    [PORT_L10N_SET_VIEWMODEL_FOV] = {
        "Weapon Field of View", "武器の視野角", "Waffen-Sichtfeld", "Champ de vision de l'arme",
        "Campo de visión del arma", "Campo de visión del arma", "Campo visivo dell'arma", "무기 시야각", "武器視野", "Campo de visão da arma"
    },
    [PORT_L10N_SET_VIEWMODEL_FOV_ABOUT] = {
        "The gun and hands' own width, apart from the view: Original keeps their authored view, so a wider view does not stretch the gun.",
        "銃と手の視野角を本体の視野と別に設定します。オリジナルは製作者の視野を保つため、広い視野でも銃が伸びません。",
        "Die eigene Breite von Waffe und Händen, getrennt von der Sicht: Original behält ihre vorgegebene Sicht, damit eine weitere Sicht die Waffe nicht verzerrt.",
        "La largeur propre de l'arme et des mains, distincte de la vue: Original garde leur vue d'origine, ainsi une vue plus large n'étire pas l'arme.",
        "La anchura propia del arma y las manos, aparte de la vista: Original mantiene su vista original, así una vista más amplia no estira el arma.",
        "La anchura propia del arma y las manos, aparte de la vista: Original mantiene su vista original, así una vista más amplia no estira el arma.",
        "L'ampiezza propria dell'arma e delle mani, separata dalla visuale: Originale mantiene la loro visuale, così una visuale più ampia non allunga l'arma.",
        "총과 손의 시야각을 본체 시야와 별도로 설정합니다. 원본은 제작된 시야를 유지하므로 넓은 시야에서도 총이 늘어나지 않습니다.",
        "槍與雙手的視野寬度，與主視野分開設定：原始會保留原本的視野，因此較寬的視野不會拉長槍身。",
        "A largura própria da arma e das mãos, separada da visão: Original mantém a visão criada, assim uma visão mais ampla não estica a arma."
    },
    [PORT_L10N_SET_CENTER_CROSSHAIR] = {
        "Center Crosshair", "クロスヘアを中央に", "Fadenkreuz zentrieren", "Centrer le réticule",
        "Centrar el punto de mira", "Centrar el punto de mira", "Centra il mirino", "조준선 중앙 정렬", "準心置中", "Centralizar a mira"
    },
    [PORT_L10N_SET_CENTER_CROSSHAIR_ABOUT] = {
        "Centered puts the reticle in the middle of the screen and aims the camera down the same line.",
        "中央にすると照準が画面中央に表示され、カメラも同じ線上を向きます。",
        "Zentriert setzt das Fadenkreuz in die Bildmitte und richtet die Kamera auf dieselbe Linie.",
        "Centré place le réticule au milieu de l'écran et aligne la caméra sur la même ligne.",
        "Centrado coloca el punto de mira en el centro de la pantalla y apunta la cámara en esa misma línea.",
        "Centrado coloca el punto de mira en el centro de la pantalla y apunta la cámara en esa misma línea.",
        "Centrato mette il mirino al centro dello schermo e punta la telecamera sulla stessa linea.",
        "중앙에 놓으면 조준선이 화면 중앙에 표시되고 카메라도 같은 선을 향합니다.",
        "置中會將準心放在畫面中央，並讓攝影機對準同一條線。",
        "Centralizada coloca a mira no centro da tela e aponta a câmera na mesma linha."
    },
    [PORT_L10N_SET_CENTER_CROSSHAIR_LOWERED] = {
        "Halo 3 (Lowered)", "Halo 3 (下段)", "Halo 3 (tiefer)", "Halo 3 (abaissé)",
        "Halo 3 (bajo)", "Halo 3 (bajo)", "Halo 3 (in basso)", "Halo 3 (아래)", "Halo 3 (下移)", "Halo 3 (abaixado)"
    },
    [PORT_L10N_CENTERED] = {
        "Centered", "中央", "Zentriert", "Centré",
        "Centrado", "Centrado", "Centrato", "중앙", "置中", "Centralizado"
    },
    [PORT_L10N_SET_RETICLE_SCALE] = {
        "Reticle Scale", "照準スケール", "Fadenkreuzgröße", "Taille du réticule",
        "Tamaño del punto de mira", "Tamaño del punto de mira", "Dimensione mirino", "조준선 크기", "準心大小", "Tamanho da mira"
    },
    [PORT_L10N_SET_RETICLE_SCALE_ABOUT] = {
        "Scales the crosshair in the middle of the screen: 50% to 200% (100% keeps the game's own size).",
        "画面中央の照準の大きさを変更します: 50%〜200% (100%はゲーム本来の大きさ)。",
        "Skaliert das Fadenkreuz in der Bildmitte: 50% bis 200% (100% behält die Größe des Spiels).",
        "Redimensionne le réticule au milieu de l'écran: 50 % à 200 % (100 % garde la taille du jeu).",
        "Escala el punto de mira en el centro de la pantalla: 50% a 200% (100% mantiene el tamaño del juego).",
        "Escala el punto de mira en el centro de la pantalla: 50% a 200% (100% mantiene el tamaño del juego).",
        "Ridimensiona il mirino al centro dello schermo: dal 50% al 200% (100% mantiene la dimensione del gioco).",
        "화면 중앙의 조준선 크기를 조절합니다: 50%~200% (100%는 게임 본래의 크기).",
        "縮放畫面中央的準心大小：50% 至 200%（100% 維持遊戲原本大小）。",
        "Redimensiona a mira no centro da tela: 50% a 200% (100% mantém o tamanho do jogo)."
    },

    // ---- Audio & Network settings ----
    [PORT_L10N_SET_MICROPHONE] = {
        "Microphone", "マイク", "Mikrofon", "Microphone",
        "Micrófono", "Micrófono", "Microfono", "마이크", "麥克風", "Microfone"
    },
    [PORT_L10N_SET_MICROPHONE_ABOUT] = {
        "Voice chat input device for multiplayer and co-op.",
        "マルチプレイヤーおよび協力プレイ用のボイスチャット入力デバイスです。",
        "Sprachchat-Eingabegerät für Multiplayer und Koop.",
        "Périphérique d'entrée du chat vocal pour le multijoueur et la coop.",
        "Dispositivo de entrada de chat de voz para multijugador y cooperativo.",
        "Dispositivo de entrada de chat de voz para multijugador y cooperativo.",
        "Dispositivo di ingresso per la chat vocale in multigiocatore e co-op.",
        "멀티플레이어 및 협동 모드의 음성 채팅 입력 장치입니다.",
        "多人遊戲與合作模式的語音聊天輸入裝置。",
        "Dispositivo de entrada de chat de voz para multijogador e cooperativo."
    },
    [PORT_L10N_SET_LAN] = {
        "System Link (LAN)", "システムリンク (LAN)", "System Link (LAN)", "Liaison multiconsole (LAN)",
        "Interconexión (LAN)", "Interconexión (LAN)", "System Link (LAN)", "시스템 연결 (LAN)", "系統連線 (LAN)", "Conexão Xbox (LAN)"
    },
    [PORT_L10N_SET_LAN_ABOUT] = {
        "System Link games with other PCs on this network.",
        "同じネットワーク上の他のPCとシステムリンク対戦を行います。",
        "System-Link-Spiele mit anderen PCs in diesem Netzwerk.",
        "Parties en Liaison multiconsole avec d'autres PC sur ce réseau.",
        "Partidas por Interconexión con otros PC de esta red.",
        "Partidas por Interconexión con otras PC de esta red.",
        "Partite System Link con altri PC su questa rete.",
        "이 네트워크의 다른 PC와 시스템 연결 게임을 플레이합니다.",
        "與此網路中的其他電腦進行系統連線遊戲。",
        "Partidas em Conexão Xbox com outros PCs nesta rede."
    },

    // ---- Mouse & Keyboard settings ----
    [PORT_L10N_SET_KBM_PRESET] = {
        "Preset", "プリセット", "Vorlage", "Préréglage",
        "Preajuste", "Preajuste", "Preset", "프리셋", "預設配置", "Predefinição"
    },
    [PORT_L10N_SET_KBM_PRESET_ABOUT] = {
        "Modern, or Classic (grenade on the right mouse button, zoom on the middle one). Sets every binding.",
        "モダン、またはクラシック (右クリックでグレネード、中クリックでズーム)。全割り当てを変更します。",
        "Modern oder Klassisch (Granate auf rechter, Zoom auf mittlerer Maustaste). Setzt alle Belegungen.",
        "Moderne ou Classique (grenade au clic droit, zoom au clic milieu). Modifie toutes les touches.",
        "Moderno o Clásico (granada en botón derecho, zoom en el central). Cambia todas las teclas.",
        "Moderno o Clásico (granada en botón derecho, zoom en el central). Cambia todas las teclas.",
        "Moderno o Classico (granata sul tasto destro, zoom sul centrale). Imposta tutti i comandi.",
        "모던 또는 클래식(우클릭 수류탄, 휠 클릭 줌). 모든 키 설정을 변경합니다.",
        "現代或經典 (滑鼠右鍵投擲手榴彈，中鍵縮放)。會套用至所有按鍵設定。",
        "Moderno ou Clássico (granada no botão direito, zoom no do meio). Define todos os atalhos."
    },
    [PORT_L10N_SET_MOUSE_SENS] = {
        "Mouse Sensitivity", "マウス感度", "Mausempfindlichkeit", "Sensibilité souris",
        "Sensibilidad del ratón", "Sensibilidad del mouse", "Sensibilità mouse", "마우스 감도", "滑鼠靈敏度", "Sensibilid. do mouse"
    },
    [PORT_L10N_SET_MOUSE_SENS_ABOUT] = {
        "How far the view turns for the mouse's motion: 0.1 to 10.0 (raw mouse: 1.0 is 0.022 degrees a count).",
        "マウスの動きに対する視点移動量: 0.1〜10.0 (ダイレクト入力時 1.0 は 0.022度/カウント)。",
        "Wie stark sich die Ansicht bei Mausbewegung dreht: 0.1 bis 10.0 (Rohdaten: 1.0 = 0.022 Grad/Schritt).",
        "Amplitude de rotation de la vue selon la souris : 0.1 à 10.0 (brut : 1.0 = 0.022 degré/pas).",
        "Cuánto gira la vista al mover el ratón: 0.1 a 10.0 (directo: 1.0 equivale a 0.022 grados).",
        "Cuánto gira la vista al mover el mouse: 0.1 a 10.0 (directo: 1.0 equivale a 0.022 grados).",
        "Quanto ruota la visuale al movimento del mouse: 0.1 a 10.0 (raw: 1.0 = 0.022 gradi per scatto).",
        "마우스 이동에 따른 시점 회전량: 0.1 ~ 10.0 (직접 입력 시 1.0 = 카운트당 0.022도).",
        "滑鼠移動對應的視角轉動量：0.1 至 10.0 (原始輸入時 1.0 為每計數 0.022 度)。",
        "Quanto a visão gira ao mover o mouse: 0.1 a 10.0 (bruto: 1.0 = 0.022 grau por contagem)."
    },
    [PORT_L10N_SET_MOUSE_ACCEL] = {
        "Mouse Acceleration", "マウス加速", "Mausbeschleunigung", "Accélération souris",
        "Aceleración del ratón", "Aceleración del mouse", "Accelerazione mouse", "마우스 가속", "滑鼠加速", "Aceleração do mouse"
    },
    [PORT_L10N_SET_MOUSE_ACCEL_ABOUT] = {
        "Scales mouse look speed up with faster movement: Off (0.0) to 2.0.",
        "速いマウス移動に合わせて視点速度を上げます: オフ (0.0)〜2.0。",
        "Erhöht die Drehgeschwindigkeit bei schnellerer Mausbewegung: Aus (0.0) bis 2.0.",
        "Augmente la vitesse de visée lors des mouvements rapides : Désactivé (0.0) à 2.0.",
        "Aumenta la velocidad de vista con movimientos rápidos: Desactivado (0.0) a 2.0.",
        "Aumenta la velocidad de vista con movimientos rápidos: Desactivado (0.0) a 2.0.",
        "Aumenta la velocità della visuale con movimenti rapidi: Disattivo (0.0) a 2.0.",
        "빠른 움직임에 따라 마우스 시점 속도를 높입니다: 끄기 (0.0) ~ 2.0.",
        "依移動速度加快滑鼠視角轉速：關閉 (0.0) 至 2.0。",
        "Aumenta a velocidade da câmera em movimentos rápidos: Desligado (0.0) a 2.0."
    },
    [PORT_L10N_SET_ZOOM_SENS] = {
        "Zoom Sensitivity", "ズーム感度", "Zoom-Empfindlichkeit", "Sensibilité zoom",
        "Sensibilidad de zoom", "Sensibilidad de zoom", "Sensibilità zoom", "줌 감도", "縮放靈敏度", "Sensibilid. do zoom"
    },
    [PORT_L10N_SET_ZOOM_SENS_ABOUT] = {
        "Mouse look sensitivity multiplier while zoomed or scoped: 0.1x to 3.0x (1.0x: unchanged).",
        "ズーム・スコープ時のマウス感度倍率: 0.1x〜3.0x (1.0x: 変更なし)。",
        "Mausempfindlichkeits-Faktor beim Zoomen oder Zielen: 0.1x bis 3.0x (1.0x: unverändert).",
        "Multiplicateur de sensibilité souris en zoom ou lunette : 0.1x à 3.0x (1.0x : inchangé).",
        "Multiplicador de sensibilidad del ratón con zoom o mira: 0.1x a 3.0x (1.0x: sin cambios).",
        "Multiplicador de sensibilidad del mouse con zoom o mira: 0.1x a 3.0x (1.0x: sin cambios).",
        "Moltiplicatore sensibilità mouse con zoom o mirino: 0.1x a 3.0x (1.0x: invariato).",
        "줌 또는 조준경 사용 시 마우스 감도 배율: 0.1x ~ 3.0x (1.0x: 변경 없음).",
        "縮放或開鏡時的滑鼠靈敏度倍率：0.1x 至 3.0x (1.0x：不變)。",
        "Multiplicador de sensibilidade do mouse com zoom ou mira: 0.1x a 3.0x (1.0x: igual)."
    },
    [PORT_L10N_SET_VEHICLE_SENS] = {
        "Vehicle Sensitivity", "乗り物感度", "Fahrzeug-Empfindlichkeit", "Sensibilité véhicule",
        "Sensibilidad en vehículo", "Sensibilidad en vehículo", "Sensibilità veicoli", "탑승물 감도", "載具靈敏度", "Sensibilid. em veículo"
    },
    [PORT_L10N_SET_VEHICLE_SENS_ABOUT] = {
        "Mouse look sensitivity multiplier while in a vehicle seat: 0.1x to 3.0x (1.0x: unchanged).",
        "乗り物搭乗時のマウス感度倍率: 0.1x〜3.0x (1.0x: 変更なし)。",
        "Mausempfindlichkeits-Faktor in einem Fahrzeug: 0.1x bis 3.0x (1.0x: unverändert).",
        "Multiplicateur de sensibilité souris dans un véhicule : 0.1x à 3.0x (1.0x : inchangé).",
        "Multiplicador de sensibilidad del ratón en un vehículo: 0.1x a 3.0x (1.0x: sin cambios).",
        "Multiplicador de sensibilidad del mouse en un vehículo: 0.1x a 3.0x (1.0x: sin cambios).",
        "Moltiplicatore sensibilità mouse su un veicolo: 0.1x a 3.0x (1.0x: invariato).",
        "탑승물 탑승 시 마우스 감도 배율: 0.1x ~ 3.0x (1.0x: 변경 없음).",
        "乘坐載具時的滑鼠靈敏度倍率：0.1x 至 3.0x (1.0x：不變)。",
        "Multiplicador de sensibilidade do mouse em veículos: 0.1x a 3.0x (1.0x: igual)."
    },
    [PORT_L10N_SET_RAW_MOUSE] = {
        "Raw Mouse", "ダイレクトマウス入力", "Maus-Rohdaten", "Souris brute",
        "Ratón sin procesar", "Entrada directa mouse", "Mouse raw", "마우스 직접 입력", "原始滑鼠輸入", "Mouse bruto"
    },
    [PORT_L10N_SET_RAW_MOUSE_ABOUT] = {
        "On: the mouse turns the view by its own motion, with no acceleration or dead zone. Off: it moves a right stick.",
        "オン: 加速やデッドゾーンなしで直接視点を操作します。オフ: 右スティックとして動作します。",
        "Ein: Direkte Mausbewegung ohne Beschleunigung oder Totzone. Aus: Emuliert den rechten Stick.",
        "Activé : visée directe sans accélération ni zone morte. Désactivé : simule le stick droit.",
        "Activado: giro directo sin aceleración ni zona muerta. Desactivado: simula el stick derecho.",
        "Activado: giro directo sin aceleración ni zona muerta. Desactivado: simula la palanca derecha.",
        "Attivo: movimento diretto senza accelerazione né zona morta. Disattivo: simula lo stick destro.",
        "켜기: 가속이나 데드존 없이 마우스 이동을 직접 반영합니다. 끄기: 오른쪽 스틱을 에뮬레이트합니다.",
        "開啟：直接以滑鼠移動轉動視角，無加速或死區。關閉：模擬右搖桿移動。",
        "Ligado: gira a câmera diretamente, sem aceleração ou zona morta. Desligado: simula o analógico direito."
    },
    [PORT_L10N_SET_INVERT_MOUSE_Y] = {
        "Invert Mouse Y", "マウスY軸反転", "Maus Y-Achse umkehren", "Inverser l'axe Y souris",
        "Invertir eje Y (ratón)", "Invertir eje Y (mouse)", "Inverti asse Y mouse", "마우스 Y축 반전", "反轉滑鼠 Y 軸", "Inverter eixo Y mouse"
    },
    [PORT_L10N_SET_INVERT_MOUSE_Y_ABOUT] = {
        "On: moving the mouse forward looks down. A controller keeps its profile's own setting.",
        "オン: マウスを前に動かすと下を向きます。コントローラーはプロフィールの設定を維持します。",
        "Ein: Maus nach vorn bewegt die Sicht nach unten. Controller behalten ihre eigene Profileinstellung.",
        "Activé : avancer la souris fait regarder en bas. Les manettes gardent le réglage du profil.",
        "Activado: mover el ratón adelante mira hacia abajo. El mando mantiene el ajuste de su perfil.",
        "Activado: mover el mouse adelante mira hacia abajo. El control mantiene el ajuste de su perfil.",
        "Attivo: spingendo il mouse avanti si guarda in basso. Il controller mantiene il profilo proprio.",
        "켜기: 마우스를 앞으로 밀면 아래를 봅니다. 컨트롤러는 프로필 자체 설정을 유지합니다.",
        "開啟：滑鼠往前推時視角往下看。控制器會維持其玩家設定檔的設定。",
        "Ligado: mover o mouse para frente olha para baixo. Controles mantêm o ajuste do perfil."
    },
    [PORT_L10N_SET_CROUCH_MODE] = {
        "Crouch Mode", "しゃがみモード", "Ducken-Modus", "Mode accroupi",
        "Modo al agacharse", "Modo al agacharse", "Modalità accovacciato", "앉기 방식", "蹲伏模式", "Modo de agachar"
    },
    [PORT_L10N_SET_CROUCH_MODE_ABOUT] = {
        "Hold: crouch while the key is down. Toggle: a press crouches and the next stands (so does a jump).",
        "長押し: キーを押している間しゃがみます。切り替え: 押すたびにしゃがみ/立ちを切り替えます。",
        "Halten: Ducken solange Taste gedrückt ist. Umschalten: Ein Druck duckt, der nächste steht auf.",
        "Maintenir : accroupi tant que la touche est enfoncée. Basculer : appui pour s'accroupir ou se relever.",
        "Mantener: agachado mientras se pulsa la tecla. Alternar: una pulsación agacha y la siguiente levanta.",
        "Mantener: agachado mientras se presiona la tecla. Alternar: presiona para agacharte o levantarte.",
        "Tieni premuto: accovacciato finché tieni il tasto. Attiva/Disattiva: premi per accovacciarti o rialzarti.",
        "길게 누르기: 키를 누르는 동안 앉습니다. 전환: 한 번 누르면 앉고 다시 누르면 일어섭니다.",
        "按住：按住按鍵時保持蹲伏。切換：按一下蹲伏，再按一下站起 (跳躍亦會站起)。",
        "Segurar: agacha enquanto a tecla estiver pressionada. Alternar: um toque agacha e o próximo levanta."
    },

    // ---- Settings hint suffixes & locks ----
    [PORT_L10N_HINT_APPLIES_NOW] = {
        " Applies now.", " 即座に適用されます。", " Gilt sofort.", " S'applique immédiatement.",
        " Se aplica al instante.", " Se aplica al instante.", " Si applica subito.", " 즉시 적용됩니다.", " 立即套用。", " Aplica-se agora."
    },
    [PORT_L10N_HINT_RESTART_TO_APPLY] = {
        " Restart Halo 3 to apply the change.",
        " 変更を適用するには Halo 3 を再起動してください。",
        " Starte Halo 3 neu, um die Änderung anzuwenden.",
        " Redémarrez Halo 3 pour appliquer le changement.",
        " Reinicia Halo 3 para aplicar el cambio.",
        " Reinicia Halo 3 para aplicar el cambio.",
        " Riavvia Halo 3 per applicare la modifica.",
        " 변경 사항을 적용하려면 Halo 3를 재시작하세요.",
        " 重新啟動 Halo 3 以套用變更。",
        " Reinicie Halo 3 para aplicar a alteração."
    },
    [PORT_L10N_HINT_APPLIES_ON_START] = {
        " Applies when Halo 3 starts.",
        " 次回の Halo 3 起動時に適用されます。",
        " Gilt beim nächsten Start von Halo 3.",
        " S'applique au démarrage de Halo 3.",
        " Se aplica al iniciar Halo 3.",
        " Se aplica al iniciar Halo 3.",
        " Si applica all'avvio di Halo 3.",
        " Halo 3 시작 시 적용됩니다.",
        " 於下次啟動 Halo 3 時套用。",
        " Aplica-se ao iniciar Halo 3."
    },
    [PORT_L10N_LOCKED_BY_ENV_FMT] = {
        "Set for this launch by %1: a launch option wins over the settings.",
        "今回の起動は %1 で設定されています (起動オプションが優先されます)。",
        "Für diesen Start durch %1 festgelegt: Startoptionen haben Vorrang.",
        "Défini pour ce lancement par %1 : une option de lancement est prioritaire.",
        "Establecido para este inicio por %1: una opción de inicio prevalece.",
        "Establecido para este inicio por %1: una opción de inicio tiene prioridad.",
        "Impostato per questo avvio da %1: un'opzione di avvio ha la precedenza.",
        "이번 실행에서는 %1(으)로 고정되어 있습니다 (실행 옵션 우선).",
        "此次啟動已由 %1 設定：啟動選項優先於遊戲設定。",
        "Definido para esta execução por %1: opções de inicialização têm prioridade."
    },
    [PORT_L10N_MIC_DISABLED_ENV] = {
        "Disabled for this launch by HALO3_VOICE=0.",
        "今回の起動では HALO3_VOICE=0 により無効化されています。",
        "Für diesen Start durch HALO3_VOICE=0 deaktiviert.",
        "Désactivé pour ce lancement par HALO3_VOICE=0.",
        "Desactivado para este inicio por HALO3_VOICE=0.",
        "Desactivado para este inicio por HALO3_VOICE=0.",
        "Disattivato per questo avvio da HALO3_VOICE=0.",
        "이번 실행에서는 HALO3_VOICE=0으로 비활성화되어 있습니다.",
        "此次啟動已由 HALO3_VOICE=0 停用。",
        "Desativado para esta execução por HALO3_VOICE=0."
    },
    [PORT_L10N_MIC_TEST_TONE_ENV] = {
        "Set for this launch by HALO3_VOICE_TEST_TONE=1.",
        "今回の起動では HALO3_VOICE_TEST_TONE=1 により設定されています。",
        "Für diesen Start durch HALO3_VOICE_TEST_TONE=1 festgelegt.",
        "Défini pour ce lancement par HALO3_VOICE_TEST_TONE=1.",
        "Establecido para este inicio por HALO3_VOICE_TEST_TONE=1.",
        "Establecido para este inicio por HALO3_VOICE_TEST_TONE=1.",
        "Impostato per questo avvio da HALO3_VOICE_TEST_TONE=1.",
        "이번 실행에서는 HALO3_VOICE_TEST_TONE=1로 설정되어 있습니다.",
        "此次啟動已由 HALO3_VOICE_TEST_TONE=1 設定。",
        "Definido para esta execução por HALO3_VOICE_TEST_TONE=1."
    },

    // ---- KBM actions, binding UI, key names ----
    [PORT_L10N_RESET_KBM_DEFAULTS] = {
        "Reset KBM Defaults", "マウス/キーボード初期化", "Tastatur/Maus zurücksetzen", "Réinitialiser souris/clavier",
        "Restablecer teclado/ratón", "Restablecer teclado/mouse", "Ripristina mouse/tastiera", "마우스/키보드 초기화", "重設滑鼠與鍵盤預設", "Redefinir mouse/teclado"
    },
    [PORT_L10N_RESET_KBM_DEFAULTS_HINT] = {
        "Restore mouse settings and all bindings for the selected preset.",
        "選択中のプリセットに合わせてマウス設定と全キー割り当てを復元します。",
        "Stellt Mauseinstellungen und alle Tastenbelegungen der gewählten Vorlage wieder her.",
        "Restaure les réglages souris et toutes les touches du préréglage choisi.",
        "Restaura los ajustes del ratón y todas las teclas del preajuste seleccionado.",
        "Restaura los ajustes del mouse y todas las teclas del preajuste seleccionado.",
        "Ripristina le impostazioni mouse e tutti i comandi del preset selezionato.",
        "선택한 프리셋의 마우스 설정 및 모든 키 배치를 복원합니다.",
        "還原所選預設配置的滑鼠設定與所有按鍵配置。",
        "Restaura os ajustes do mouse e todos os atalhos da predefinição selecionada."
    },
    [PORT_L10N_KBM_BINDINGS_RESET_NOTICE] = {
        "Every binding is back to its preset default.",
        "すべてのキー割り当てをプリセットの既定値に戻しました。",
        "Alle Tastenbelegungen auf Vorlagen-Standard zurückgesetzt.",
        "Toutes les touches sont revenues aux valeurs du préréglage.",
        "Todas las teclas han vuelto al valor del preajuste.",
        "Todas las teclas volvieron al valor del preajuste.",
        "Tutti i comandi sono tornati ai valori del preset.",
        "모든 키 설정이 프리셋 기본값으로 복원되었습니다.",
        "所有按鍵已還原為預設配置。",
        "Todos os atalhos voltaram ao padrão da predefinição."
    },
    [PORT_L10N_KBM_PRESS_KEY] = {
        "Press a key...", "キーを入力...", "Taste drücken...", "Appuyez sur une touche...",
        "Pulsa una tecla...", "Presiona una tecla...", "Premi un tasto...", "키를 누르세요...", "請按任一鍵...", "Pressione uma tecla..."
    },
    [PORT_L10N_KBM_CAPTURE_HINT] = {
        "Press a key or mouse button. Delete clears this binding. Esc cancels.",
        "キーまたはマウスボタンを押してください。Deleteで解除、Escでキャンセル。",
        "Taste oder Maustaste drücken. Entf löscht die Belegung. Esc bricht ab.",
        "Appuyez sur une touche ou un bouton souris. Suppr efface. Échap annule.",
        "Pulsa una tecla o botón del ratón. Supr borra la asignación. Esc cancela.",
        "Presiona una tecla o botón del mouse. Supr borra la asignación. Esc cancela.",
        "Premi un tasto o pulsante del mouse. Canc rimuove. Esc annulla.",
        "키 또는 마우스 버튼을 누르세요. Delete로 해제, Esc로 취소합니다.",
        "請按下按鍵或滑鼠按鍵。Delete 清除設定，Esc 取消。",
        "Pressione uma tecla ou botão do mouse. Delete limpa. Esc cancela."
    },
    [PORT_L10N_KBM_SLOT_HINT] = {
        "Choose the primary or alternate with Left / Right. Select to change the binding.",
        "左右でメイン/サブを選び、決定で割り当てを変更します。",
        "Wähle Primär oder Alternativ mit Links / Rechts. Auswählen zum Ändern.",
        "Choisissez principal ou secondaire avec Gauche / Droite. Sélectionnez pour modifier.",
        "Elige principal o alternativa con Izquierda / Derecha. Selecciona para cambiar.",
        "Elige principal o alternativa con Izquierda / Derecha. Selecciona para cambiar.",
        "Scegli primario o alternativo con Sinistra / Destra. Seleziona per cambiare.",
        "좌/우로 기본 또는 보조 슬롯을 선택하고 눌러 키를 변경하세요.",
        "使用左 / 右選擇主要或次要欄位，選取即可更改按鍵。",
        "Escolha principal ou alternativo com Esquerda / Direita. Selecione para alterar."
    },
    [PORT_L10N_KBM_ESCAPE_FIXED_HINT] = {
        "Escape always opens the pause menu and cancels binding capture.",
        "Escは常にポーズメニューを開き、キー入力待ちをキャンセルします。",
        "Escape öffnet immer das Pausenmenü und bricht die Tastenerfassung ab.",
        "Échap ouvre toujours le menu pause et annule la capture de touche.",
        "Escape siempre abre el menú de pausa y cancela la captura de tecla.",
        "Escape siempre abre el menú de pausa y cancela la captura de tecla.",
        "Escape apre sempre il menu pausa e annulla l'acquisizione del tasto.",
        "Esc 키는 항상 일시 중지 메뉴를 열고 키 입력을 취소합니다.",
        "Esc 鍵固定用於開啟暫停選單及取消按鍵設定。",
        "Escape sempre abre o menu de pausa e cancela a captura de tecla."
    },
    [PORT_L10N_KBM_NOT_CHANGED] = {
        "Not changed.", "変更されませんでした。", "Nicht geändert.", "Non modifié.",
        "Sin cambios.", "Sin cambios.", "Non modificato.", "변경되지 않았습니다.", "未變更。", "Não alterado."
    },
    [PORT_L10N_KBM_KEY_RESERVED] = {
        "That key is reserved.", "そのキーは予約されています。", "Diese Taste ist reserviert.", "Cette touche est réservée.",
        "Esa tecla está reservada.", "Esa tecla está reservada.", "Quel tasto è riservato.", "해당 키는 예약되어 있습니다.", "此按鍵為系統保留。", "Esta tecla é reservada."
    },
    [PORT_L10N_KBM_UNBOUND] = {
        "UNBOUND", "未割り当て", "NICHT BELEGT", "NON ASSIGNÉ",
        "SIN ASIGNAR", "SIN ASIGNAR", "NON ASSEGNATO", "미지정", "未指定", "SEM ATALHO"
    },
    [PORT_L10N_KBM_UNBOUND_TITLE] = {
        "Unbound", "未割り当て", "Nicht belegt", "Non assigné",
        "Sin asignar", "Sin asignar", "Non assegnato", "미지정", "未指定", "Sem atalho"
    },

    [PORT_L10N_ACT_MOVE_FORWARD] = {
        "Move Forward", "前進", "Vorwärts", "Avancer",
        "Avanzar", "Avanzar", "Avanti", "앞으로 이동", "前進", "Mover para frente"
    },
    [PORT_L10N_ACT_MOVE_BACK] = {
        "Move Back", "後退", "Rückwärts", "Reculer",
        "Retroceder", "Retroceder", "Indietro", "뒤로 이동", "後退", "Mover para trás"
    },
    [PORT_L10N_ACT_MOVE_LEFT] = {
        "Move Left", "左へ移動", "Links", "Gauche",
        "Izquierda", "Izquierda", "Sinistra", "왼쪽으로 이동", "向左移動", "Mover à esquerda"
    },
    [PORT_L10N_ACT_MOVE_RIGHT] = {
        "Move Right", "右へ移動", "Rechts", "Droite",
        "Derecha", "Derecha", "Destra", "오른쪽으로 이동", "向右移動", "Mover à direita"
    },
    [PORT_L10N_ACT_JUMP] = {
        "Jump", "ジャンプ", "Springen", "Sauter",
        "Saltar", "Saltar", "Salto", "점프", "跳躍", "Saltar"
    },
    [PORT_L10N_ACT_CROUCH] = {
        "Crouch", "しゃがむ", "Ducken", "S'accroupir",
        "Agacharse", "Agacharse", "Abbassati", "앉기", "蹲伏", "Agachar"
    },
    [PORT_L10N_ACT_FIRE] = {
        "Fire Weapon", "武器を撃つ", "Waffe abfeuern", "Tirer",
        "Disparar arma", "Disparar arma", "Spara", "무기 발사", "發射武器", "Disparar arma"
    },
    [PORT_L10N_ACT_ZOOM] = {
        "Zoom", "ズーム", "Zoom", "Zoom",
        "Zoom", "Zoom", "Zoom", "줌", "縮放", "Zoom"
    },
    [PORT_L10N_ACT_FIRE_LEFT] = {
        "Fire Left Weapon", "左武器を撃つ", "Linke Waffe feuern", "Tirer (arme gauche)",
        "Disparar arma izq.", "Disparar arma izq.", "Spara arma sinistra", "왼손 무기 발사", "發射左手武器", "Disparar arma esq."
    },
    [PORT_L10N_ACT_MELEE] = {
        "Melee", "近接攻撃", "Nahkampf", "Combat rapproché",
        "Cuerpo a cuerpo", "Cuerpo a cuerpo", "Corpo a corpo", "근접전", "近戰", "Corpo a corpo"
    },
    [PORT_L10N_ACT_THROW_GRENADE] = {
        "Throw Grenade", "グレネード投下", "Granate werfen", "Lancer grenade",
        "Lanzar granada", "Lanzar granada", "Lancia granata", "수류탄 투척", "投擲手榴彈", "Lançar granada"
    },
    [PORT_L10N_ACT_RELOAD] = {
        "Reload", "リロード", "Nachladen", "Recharger",
        "Recargar", "Recargar", "Ricarica", "재장전", "裝填彈藥", "Recarregar"
    },
    [PORT_L10N_ACT_ACTION] = {
        "Action / Enter Vehicle", "アクション / 搭乗", "Aktion / Einsteigen", "Action / Entrer véhicule",
        "Acción / Subir vehículo", "Acción / Subir vehículo", "Azione / Entra veicolo", "상호작용 / 탑승", "互動 / 搭乘載具", "Ação / Entrar veículo"
    },
    [PORT_L10N_ACT_USE_EQUIPMENT] = {
        "Use Equipment", "装備の使用", "Ausrüstung verwenden", "Utiliser équipement",
        "Usar equipo", "Usar equipo", "Usa equipaggiamento", "장비 사용", "使用裝備", "Usar equipamento"
    },
    [PORT_L10N_ACT_SWITCH_WEAPON] = {
        "Switch Weapon", "武器切り替え", "Waffe wechseln", "Changer d'arme",
        "Cambiar de arma", "Cambiar de arma", "Cambia arma", "무기 교체", "切換武器", "Trocar de arma"
    },
    [PORT_L10N_ACT_SWITCH_GRENADE] = {
        "Switch Grenade", "グレネード切替", "Granate wechseln", "Changer de grenade",
        "Cambiar granada", "Cambiar granada", "Cambia granata", "수류탄 교체", "切換手榴彈", "Trocar granada"
    },
    [PORT_L10N_ACT_FLASHLIGHT] = {
        "Flashlight", "フラッシュライト", "Taschenlampe", "Lampe torche",
        "Linterna", "Linterna", "Torcia", "손전등", "手電筒", "Lanterna"
    },
    [PORT_L10N_ACT_VEHICLE_BOOST] = {
        "Vehicle Boost", "乗り物ブースト", "Fahrzeug-Boost", "Boost véhicule",
        "Impulso de vehículo", "Turbo de vehículo", "Turbo veicolo", "탑승물 부스트", "載具加速", "Impulso de veículo"
    },
    [PORT_L10N_ACT_DPAD_UP] = {
        "D-Pad Up", "方向パッド 上", "Steuerkreuz Hoch", "Croix Haut",
        "Cruceta arriba", "Cruceta arriba", "Croce Su", "방향 패드 위", "方向鍵上", "Direcional Cima"
    },
    [PORT_L10N_ACT_DPAD_DOWN] = {
        "D-Pad Down", "方向パッド 下", "Steuerkreuz Runter", "Croix Bas",
        "Cruceta abajo", "Cruceta abajo", "Croce Giù", "방향 패드 아래", "方向鍵下", "Direcional Baixo"
    },
    [PORT_L10N_ACT_DPAD_LEFT] = {
        "D-Pad Left", "方向パッド 左", "Steuerkreuz Links", "Croix Gauche",
        "Cruceta izquierda", "Cruceta izquierda", "Croce Sinistra", "방향 패드 왼쪽", "方向鍵左", "Direcional Esquerda"
    },
    [PORT_L10N_ACT_DPAD_RIGHT] = {
        "D-Pad Right", "方向パッド 右", "Steuerkreuz Rechts", "Croix Droite",
        "Cruceta derecha", "Cruceta derecha", "Croce Destra", "방향 패드 오른쪽", "方向鍵右", "Direcional Direita"
    },
    [PORT_L10N_ACT_SCOREBOARD] = {
        "Scoreboard", "スコアボード", "Punktetafel", "Tableau des scores",
        "Marcador", "Marcador", "Classifica", "점수판", "計分板", "Placar"
    },
    [PORT_L10N_ACT_PAUSE] = {
        "Pause Menu", "ポーズメニュー", "Pausenmenü", "Menu pause",
        "Menú de pausa", "Menú de pausa", "Menu pausa", "일시 중지 메뉴", "暫停選單", "Menu de pausa"
    },

    // ---- Key names ----
    [PORT_L10N_KEY_SPACE] = {
        "SPACE", "スペース", "LEERTASTE", "ESPACE",
        "ESPACIO", "ESPACIO", "SPAZIO", "스페이스", "空白鍵", "ESPAÇO"
    },
    [PORT_L10N_KEY_ENTER] = {
        "ENTER", "ENTER", "EINGABE", "ENTRÉE",
        "INTRO", "ENTER", "INVIO", "ENTER", "ENTER", "ENTER"
    },
    [PORT_L10N_KEY_BACKSPACE] = {
        "BACKSPACE", "BACKSPACE", "RÜCKTASTE", "RETOUR ARR.",
        "RETROCESO", "RETROCESO", "BACKSPACE", "백스페이스", "退格鍵", "BACKSPACE"
    },
    [PORT_L10N_KEY_UP] = {
        "UP", "上", "HOCH", "HAUT", "ARRIBA", "ARRIBA", "SU", "위", "上", "CIMA"
    },
    [PORT_L10N_KEY_DOWN] = {
        "DOWN", "下", "RUNTER", "BAS", "ABAJO", "ABAJO", "GIÙ", "아래", "下", "BAIXO"
    },
    [PORT_L10N_KEY_LEFT] = {
        "LEFT", "左", "LINKS", "GAUCHE", "IZQUIERDA", "IZQUIERDA", "SINISTRA", "왼쪽", "左", "ESQUERDA"
    },
    [PORT_L10N_KEY_RIGHT] = {
        "RIGHT", "右", "RECHTS", "DROITE", "DERECHA", "DERECHA", "DESTRA", "오른쪽", "右", "DIREITA"
    },
    [PORT_L10N_KEY_LSHIFT] = {
        "LEFT SHIFT", "左SHIFT", "L. UMSCHALT", "MAJ GAUCHE",
        "MAYÚS IZQ.", "SHIFT IZQ.", "MAIUSC SX", "왼쪽 SHIFT", "左 SHIFT", "SHIFT ESQ."
    },
    [PORT_L10N_KEY_RSHIFT] = {
        "RIGHT SHIFT", "右SHIFT", "R. UMSCHALT", "MAJ DROITE",
        "MAYÚS DER.", "SHIFT DER.", "MAIUSC DX", "오른쪽 SHIFT", "右 SHIFT", "SHIFT DIR."
    },
    [PORT_L10N_KEY_LCTRL] = {
        "LEFT CTRL", "左CTRL", "L. STRG", "CTRL GAUCHE",
        "CTRL IZQ.", "CTRL IZQ.", "CTRL SX", "왼쪽 CTRL", "左 CTRL", "CTRL ESQ."
    },
    [PORT_L10N_KEY_RCTRL] = {
        "RIGHT CTRL", "右CTRL", "R. STRG", "CTRL DROITE",
        "CTRL DER.", "CTRL DER.", "CTRL DX", "오른쪽 CTRL", "右 CTRL", "CTRL DIR."
    },
    [PORT_L10N_KEY_LALT] = {
        "LEFT ALT", "左ALT", "L. ALT", "ALT GAUCHE",
        "ALT IZQ.", "ALT IZQ.", "ALT SX", "왼쪽 ALT", "左 ALT", "ALT ESQ."
    },
    [PORT_L10N_KEY_RALT] = {
        "RIGHT ALT", "右ALT", "R. ALT", "ALT DROITE",
        "ALT DER.", "ALT DER.", "ALT DX", "오른쪽 ALT", "右 ALT", "ALT DIR."
    },
    [PORT_L10N_KEY_CAPSLOCK] = {
        "CAPS LOCK", "CAPS LOCK", "FESTSTELL", "VERR. MAJ",
        "BLOQ MAYÚS", "BLOQ MAYÚS", "BLOC MAIUSC", "CAPS LOCK", "CAPS LOCK", "CAPS LOCK"
    },
    [PORT_L10N_KEY_DELETE] = {
        "DELETE", "DELETE", "ENTF", "SUPPR",
        "SUPR", "SUPR", "CANC", "DELETE", "DELETE", "DELETE"
    },
    [PORT_L10N_KEY_LMB] = {
        "LMB", "左クリック", "LMT", "CLIC GAUCHE",
        "CLIC IZQ.", "CLIC IZQ.", "TASTO SX", "좌클릭", "滑鼠左鍵", "BOTÃO ESQ."
    },
    [PORT_L10N_KEY_RMB] = {
        "RMB", "右クリック", "RMT", "CLIC DROIT",
        "CLIC DER.", "CLIC DER.", "TASTO DX", "우클릭", "滑鼠右鍵", "BOTÃO DIR."
    },
    [PORT_L10N_KEY_MMB] = {
        "MMB", "中クリック", "MMT", "CLIC MILIEU",
        "CLIC CENTRAL", "CLIC CENTRAL", "TASTO CENT.", "휠 클릭", "滑鼠中鍵", "BOTÃO MEIO"
    },
    [PORT_L10N_KEY_MOUSE4] = {
        "MOUSE 4", "マウス 4", "MAUS 4", "SOURIS 4",
        "RATÓN 4", "MOUSE 4", "MOUSE 4", "마우스 4", "滑鼠 4", "MOUSE 4"
    },
    [PORT_L10N_KEY_MOUSE5] = {
        "MOUSE 5", "マウス 5", "MAUS 5", "SOURIS 5",
        "RATÓN 5", "MOUSE 5", "MOUSE 5", "마우스 5", "滑鼠 5", "MOUSE 5"
    },
    [PORT_L10N_KEY_WHEEL_UP] = {
        "WHEEL UP", "ホイール上", "MAUSRAD HOCH", "MOLETTE HAUT",
        "RUEDA ARRIBA", "RUEDA ARRIBA", "ROTELLA SU", "휠 위로", "滾輪上", "ROLA CIMA"
    },
    [PORT_L10N_KEY_WHEEL_DOWN] = {
        "WHEEL DOWN", "ホイール下", "MAUSRAD RUNTER", "MOLETTE BAS",
        "RUEDA ABAJO", "RUEDA ABAJO", "ROTELLA GIÙ", "휠 아래로", "滾輪下", "ROLA BAIXO"
    },
    [PORT_L10N_KEY_WHEEL] = {
        "WHEEL", "ホイール", "MAUSRAD", "MOLETTE",
        "RUEDA", "RUEDA", "ROTELLA", "마우스 휠", "滑鼠滾輪", "ROLA MOUSE"
    },

    // ---- MOTD continue ----
    [PORT_L10N_CONTINUE] = {
        "Continue", "続ける", "Weiter", "Continuer",
        "Continuar", "Continuar", "Continua", "계속", "繼續", "Continuar"
    },

    // ---- Xbox Guide: titles, menu items, tabs, footers ----
    [PORT_L10N_GUIDE_TITLE] = {
        "Guide", "ガイド", "Guide", "Guide",
        "Guía", "Guía", "Guida", "가이드", "指南", "Guia"
    },
    [PORT_L10N_GUIDE_SYSTEM_GUIDE] = {
        "System Guide", "システムガイド", "System-Guide", "Guide système",
        "Guía del sistema", "Guía del sistema", "Guida di sistema", "시스템 가이드", "系統指南", "Guia do sistema"
    },
    [PORT_L10N_GUIDE_SELECT] = {
        "Select", "選択", "Auswählen", "Sélectionner",
        "Seleccionar", "Seleccionar", "Seleziona", "선택", "選取", "Selecionar"
    },
    [PORT_L10N_GUIDE_BACK] = {
        "Back", "戻る", "Zurück", "Retour",
        "Atrás", "Atrás", "Indietro", "뒤로", "返回", "Voltar"
    },
    [PORT_L10N_GUIDE_CLOSE] = {
        "Close", "閉じる", "Schließen", "Fermer",
        "Cerrar", "Cerrar", "Chiudi", "닫기", "關閉", "Fechar"
    },
    [PORT_L10N_GUIDE_DONE] = {
        "Done", "完了", "Fertig", "Terminé",
        "Hecho", "Listo", "Fatto", "완료", "完成", "Pronto"
    },
    [PORT_L10N_GUIDE_CANCEL] = {
        "Cancel", "キャンセル", "Abbrechen", "Annuler",
        "Cancelar", "Cancelar", "Annulla", "취소", "取消", "Cancelar"
    },
    [PORT_L10N_GUIDE_DELETE] = {
        "Delete", "削除", "Löschen", "Effacer",
        "Borrar", "Borrar", "Elimina", "삭제", "刪除", "Apagar"
    },
    [PORT_L10N_GUIDE_SHIFT] = {
        "Shift", "シフト", "Umschalt", "Maj",
        "Mayús", "Mayús", "Maiusc", "시프트", "切換大小寫", "Shift"
    },
    [PORT_L10N_GUIDE_SPACE] = {
        "Space", "スペース", "Leer", "Espace",
        "Espacio", "Espacio", "Spazio", "공백", "空白", "Espaço"
    },
    [PORT_L10N_GUIDE_PASTE] = {
        "Paste", "貼り付け", "Einfügen", "Coller",
        "Pegar", "Pegar", "Incolla", "붙여넣기", "貼上", "Colar"
    },
    [PORT_L10N_GUIDE_DEL_SHORT] = {
        "Del", "削除", "Entf", "Suppr",
        "Supr", "Supr", "Canc", "삭제", "刪除", "Del"
    },
    [PORT_L10N_GUIDE_OK] = {
        "OK", "OK", "OK", "OK",
        "Aceptar", "Aceptar", "OK", "확인", "確定", "OK"
    },
    [PORT_L10N_GUIDE_RESUME_GAME] = {
        "Resume Game", "ゲーム再開", "Spiel fortsetzen", "Reprendre la partie",
        "Reanudar partida", "Reanudar partida", "Riprendi partita", "게임 계속하기", "繼續遊戲", "Continuar jogo"
    },
    [PORT_L10N_GUIDE_PROFILES] = {
        "Profiles", "プロフィール", "Profile", "Profils",
        "Perfiles", "Perfiles", "Profili", "프로필", "玩家設定檔", "Perfis"
    },
    [PORT_L10N_GUIDE_ACHIEVEMENTS] = {
        "Achievements", "実績", "Erfolge", "Succès",
        "Logros", "Logros", "Obiettivi", "도전 과제", "成就", "Conquistas"
    },
    [PORT_L10N_GUIDE_FRIENDS] = {
        "Friends", "フレンド", "Freunde", "Amis",
        "Amigos", "Amigos", "Amici", "친구", "好友", "Amigos"
    },
    [PORT_L10N_GUIDE_PLAYERS_TAB] = {
        "Players", "プレイヤー", "Spieler", "Joueurs",
        "Jugadores", "Jugadores", "Giocatori", "플레이어", "玩家", "Jogadores"
    },
    [PORT_L10N_GUIDE_RECENT_PLAYERS] = {
        "Recent Players", "最近のプレイヤー", "Letzte Spieler", "Joueurs récents",
        "Jugadores recientes", "Jugadores recientes", "Giocatori recenti", "최근 플레이어", "最近的玩家", "Jogadores recentes"
    },
    [PORT_L10N_GUIDE_MESSAGES] = {
        "Messages", "メッセージ", "Nachrichten", "Messages",
        "Mensajes", "Mensajes", "Messaggi", "메시지", "訊息", "Mensagens"
    },
    [PORT_L10N_GUIDE_COMPOSE_MESSAGE] = {
        "Compose Message", "メッセージ作成", "Nachricht verfassen", "Écrire un message",
        "Redactar mensaje", "Escribir mensaje", "Scrivi messaggio", "메시지 작성", "撰寫訊息", "Escrever mensagem"
    },
    [PORT_L10N_GUIDE_INVITE_TO_GAME] = {
        "Invite to Game", "ゲームに招待", "Zum Spiel einladen", "Inviter à jouer",
        "Invitar a partida", "Invitar a partida", "Invita a giocare", "게임에 초대", "邀請加入遊戲", "Convidar para jogo"
    },
    [PORT_L10N_GUIDE_FRIEND_REQUEST] = {
        "Friend Request", "フレンド依頼", "Freundschaftsanfrage", "Demande d'ami",
        "Solicitud de amigo", "Solicitud de amigo", "Richiesta amico", "친구 요청", "好友邀請", "Pedido de amizade"
    },
    [PORT_L10N_GUIDE_GAMER_CARD] = {
        "Gamer Card", "ゲーマーカード", "Spielerkarte", "Carte de joueur",
        "Tarjeta de jugador", "Tarjeta de jugador", "Scheda giocatore", "게이머 카드", "玩家資訊卡", "Cartão de jogador"
    },
    [PORT_L10N_GUIDE_PLAYER_REVIEW] = {
        "Player Review", "プレイヤー評価", "Spielerbewertung", "Évaluer le joueur",
        "Evaluar jugador", "Evaluar jugador", "Valuta giocatore", "플레이어 평가", "玩家評價", "Avaliar jogador"
    },
    [PORT_L10N_GUIDE_COPY_LOBBY_CODE] = {
        "Copy Lobby Code", "ロビーコードをコピー", "Lobby-Code kopieren", "Copier code du salon",
        "Copiar código de sala", "Copiar código de sala", "Copia codice sala", "로비 코드 복사", "複製大廳代碼", "Copiar código da sala"
    },
    [PORT_L10N_GUIDE_JOIN_BY_LOBBY_CODE] = {
        "Join by Lobby Code", "ロビーコードで参加", "Mit Lobby-Code beitreten", "Rejoindre par code",
        "Unirse por código", "Unirse por código", "Unisciti con codice", "로비 코드로 참가", "以大廳代碼加入", "Entrar por código"
    },
    [PORT_L10N_GUIDE_SIGN_OUT] = {
        "Sign Out", "サインアウト", "Abmelden", "Se déconnecter",
        "Cerrar sesión", "Cerrar sesión", "Disconnetti", "로그아웃", "登出", "Sair"
    },
    [PORT_L10N_GUIDE_CLOSE_GAME] = {
        "Close Game", "ゲームを終了", "Spiel beenden", "Quitter le jeu",
        "Cerrar juego", "Cerrar juego", "Esci dal gioco", "게임 종료", "關閉遊戲", "Fechar jogo"
    },

    // ---- Xbox Guide: Language page ----
    [PORT_L10N_GUIDE_LANG_BODY] = {
        "Select a language pack from this disc. Applies immediately.",
        "このディスクの言語パックを選択します。即座に適用されます。",
        "Wähle ein Sprachpaket von dieser Disc. Gilt sofort.",
        "Choisissez une langue de ce disque. S'applique immédiatement.",
        "Elige un idioma de este disco. Se aplica al instante.",
        "Elige un idioma de este disco. Se aplica al instante.",
        "Seleziona una lingua da questo disco. Si applica subito.",
        "이 디스크의 언어 팩을 선택하세요. 즉시 적용됩니다.",
        "請選擇此光碟的語言套件，並立即套用。",
        "Selecione um pacote de idioma deste disco. Aplica-se agora."
    },
    [PORT_L10N_GUIDE_LANG_SELECTED] = {
        "Selected", "選択中", "Ausgewählt", "Sélectionné",
        "Seleccionado", "Seleccionado", "Selezionato", "선택됨", "已選取", "Selecionado"
    },
    [PORT_L10N_GUIDE_LANG_LOCKED] = {
        "Set for this launch by HALO3_LANGUAGE.",
        "今回の起動は HALO3_LANGUAGE で設定されています。",
        "Für diesen Start durch HALO3_LANGUAGE festgelegt.",
        "Défini pour ce lancement par HALO3_LANGUAGE.",
        "Establecido para este inicio por HALO3_LANGUAGE.",
        "Establecido para este inicio por HALO3_LANGUAGE.",
        "Impostato per questo avvio da HALO3_LANGUAGE.",
        "이번 실행에서는 HALO3_LANGUAGE로 설정되어 있습니다.",
        "此次啟動已由 HALO3_LANGUAGE 設定。",
        "Definido para esta execução por HALO3_LANGUAGE."
    },
    [PORT_L10N_GUIDE_LANG_ABOUT] = {
        "Choose a language pack from this disc (defaults to English if unavailable).",
        "このディスクの言語パックを選択します (未収録の場合は英語)。",
        "Wähle ein Sprachpaket von dieser Disc (sonst Englisch).",
        "Choisissez une langue de ce disque (anglais par défaut).",
        "Elige un idioma de este disco (inglés si no está disponible).",
        "Elige un idioma de este disco (inglés si no está disponible).",
        "Scegli una lingua da questo disco (inglese se assente).",
        "이 디스크의 언어 팩을 선택합니다 (미지원 시 영어 기본값).",
        "選擇此光碟的語言套件 (若無則預設為英文)。",
        "Escolha um idioma deste disco (inglês se indisponível)."
    },
    [PORT_L10N_GUIDE_LANG_RESTART_ABOUT] = {
        "Restart Halo 3 to apply the selected language.",
        "選択した言語を適用するには Halo 3 を再起動してください。",
        "Starte Halo 3 neu, um die gewählte Sprache anzuwenden.",
        "Redémarrez Halo 3 pour appliquer la langue sélectionnée.",
        "Reinicia Halo 3 para aplicar el idioma seleccionado.",
        "Reinicia Halo 3 para aplicar el idioma seleccionado.",
        "Riavvia Halo 3 per applicare la lingua selezionata.",
        "선택한 언어를 적용하려면 Halo 3를 재시작하세요.",
        "重新啟動 Halo 3 以套用所選語言。",
        "Reinicie Halo 3 para aplicar o idioma selecionado."
    },
    [PORT_L10N_GUIDE_LANG_SET_FMT] = {
        "Language set to %1.", "言語を %1 に設定しました。", "Sprache auf %1 eingestellt.", "Langue définie sur %1.",
        "Idioma cambiado a %1.", "Idioma cambiado a %1.", "Lingua impostata su %1.", "언어가 %1(으)로 설정되었습니다.", "語言已設為 %1。", "Idioma definido para %1."
    },
    [PORT_L10N_GUIDE_LANG_ALREADY_FMT] = {
        "Language is already %1.", "言語はすでに %1 です。", "Sprache ist bereits %1.", "La langue est déjà %1.",
        "El idioma ya es %1.", "El idioma ya es %1.", "La lingua è già %1.", "언어가 이미 %1입니다.", "語言已經是 %1。", "O idioma já é %1."
    },

    // ---- Xbox Guide: Profiles & Sign-in ----
    [PORT_L10N_GUIDE_PLAYER_FMT] = {
        "Player %1", "プレイヤー %1", "Spieler %1", "Joueur %1",
        "Jugador %1", "Jugador %1", "Giocatore %1", "플레이어 %1", "玩家 %1", "Jogador %1"
    },
    [PORT_L10N_GUIDE_CONTROLLER_FMT] = {
        "Controller %1", "コントローラー %1", "Controller %1", "Manette %1",
        "Mando %1", "Control %1", "Controller %1", "컨트롤러 %1", "控制器 %1", "Controle %1"
    },
    [PORT_L10N_GUIDE_CONTROLLER_LIVE_FMT] = {
        "Controller %1 (Live)", "コントローラー %1 (Live)", "Controller %1 (Live)", "Manette %1 (Live)",
        "Mando %1 (Live)", "Control %1 (Live)", "Controller %1 (Live)", "컨트롤러 %1 (Live)", "控制器 %1 (Live)", "Controle %1 (Live)"
    },
    [PORT_L10N_GUIDE_NOT_SIGNED_IN] = {
        "Not signed in", "未サインイン", "Nicht angemeldet", "Non connecté",
        "Sin sesión", "Sin sesión", "Non connesso", "로그인 안 됨", "未登入", "Não conectado"
    },
    [PORT_L10N_GUIDE_SIGN_IN] = {
        "Sign In", "サインイン", "Anmelden", "Connexion",
        "Iniciar sesión", "Iniciar sesión", "Accedi", "로그인", "登入", "Entrar"
    },
    [PORT_L10N_GUIDE_MANAGE] = {
        "Manage", "管理", "Verwalten", "Gérer",
        "Gestionar", "Administrar", "Gestisci", "관리", "管理", "Gerenciar"
    },
    [PORT_L10N_GUIDE_CHOOSE_PROFILE] = {
        "Choose Profile", "プロフィール選択", "Profil wählen", "Choisir un profil",
        "Elegir perfil", "Elegir perfil", "Scegli profilo", "프로필 선택", "選擇設定檔", "Escolher perfil"
    },
    [PORT_L10N_GUIDE_SELECT_PROFILE_FMT] = {
        "Select a profile for Player %1.", "プレイヤー %1 のプロフィールを選択してください。", "Wähle ein Profil für Spieler %1.", "Sélectionnez un profil pour Joueur %1.",
        "Selecciona un perfil para Jugador %1.", "Selecciona un perfil para Jugador %1.", "Seleziona un profilo per Giocatore %1.", "플레이어 %1의 프로필을 선택하세요.", "請選擇玩家 %1 的設定檔。", "Selecione um perfil para o Jogador %1."
    },
    [PORT_L10N_GUIDE_SIGNED_IN_COUNT_FMT] = {
        "%1 OF 4 SIGNED IN", "%1/4 サインイン中", "%1 VON 4 ANGEMELDET", "%1 SUR 4 CONNECTÉS",
        "%1 DE 4 CONECTADOS", "%1 DE 4 CONECTADOS", "%1 DI 4 CONNESSI", "4명 중 %1명 로그인", "已登入 %1/4", "%1 DE 4 CONECTADOS"
    },
    [PORT_L10N_GUIDE_SIGNED_IN] = {
        "Signed in", "サインイン中", "Angemeldet", "Connecté",
        "Conectado", "Conectado", "Connesso", "로그인됨", "已登入", "Conectado"
    },
    [PORT_L10N_GUIDE_SIGNED_IN_LIVE] = {
        "Signed in (Live)", "サインイン中 (Live)", "Angemeldet (Live)", "Connecté (Live)",
        "Conectado (Live)", "Conectado (Live)", "Connesso (Live)", "로그인됨 (Live)", "已登入 (Live)", "Conectado (Live)"
    },
    [PORT_L10N_GUIDE_LOCAL] = {
        "Local", "ローカル", "Lokal", "Local",
        "Local", "Local", "Locale", "로컬", "本機", "Local"
    },
    [PORT_L10N_GUIDE_LOCAL_PROFILE] = {
        "Local Profile", "ローカルプロフィール", "Lokales Profil", "Profil local",
        "Perfil local", "Perfil local", "Profilo locale", "로컬 프로필", "本機設定檔", "Perfil local"
    },
    [PORT_L10N_GUIDE_GUEST] = {
        "Guest", "ゲスト", "Gast", "Invité",
        "Invitado", "Invitado", "Ospite", "게스트", "訪客", "Convidado"
    },
    [PORT_L10N_GUIDE_GUEST_OF_FMT] = {
        "Guest of %1", "%1 のゲスト", "Gast von %1", "Invité de %1",
        "Invitado de %1", "Invitado de %1", "Ospite di %1", "%1의 게스트", "%1 的訪客", "Convidado de %1"
    },
    [PORT_L10N_GUIDE_OF_FMT] = {
        "of %1", "%1 のゲスト", "von %1", "de %1",
        "de %1", "de %1", "di %1", "%1의", "%1 的", "de %1"
    },
    [PORT_L10N_GUIDE_CTRL_CONNECTED] = {
        "Controller Connected", "コントローラー接続済み", "Controller verbunden", "Manette connectée",
        "Mando conectado", "Control conectado", "Controller connesso", "컨트롤러 연결됨", "控制器已連接", "Controle conectado"
    },
    [PORT_L10N_GUIDE_CTRL_DISCONNECTED] = {
        "Controller Disconnected", "コントローラー未接続", "Controller getrennt", "Manette déconnectée",
        "Mando desconectado", "Control desconectado", "Controller disconnesso", "컨트롤러 연결 끊김", "控制器已中斷連線", "Controle desconectado"
    },
    [PORT_L10N_GUIDE_READY_TO_SIGN_IN] = {
        "Ready to Sign In", "サインイン可能", "Bereit zum Anmelden", "Prêt à se connecter",
        "Listo para iniciar sesión", "Listo para iniciar sesión", "Pronto per accedere", "로그인 준비 완료", "準備登入", "Pronto para entrar"
    },
    [PORT_L10N_GUIDE_CONNECT_CONTROLLER] = {
        "Connect Controller", "コントローラーを接続", "Controller verbinden", "Connecter une manette",
        "Conectar mando", "Conectar control", "Collega controller", "컨트롤러 연결", "連接控制器", "Conectar controle"
    },
    [PORT_L10N_GUIDE_SIGN_IN_LIVE] = {
        "Sign in to SlopBox Live", "SlopBox Live にサインイン", "Bei SlopBox Live anmelden", "Connexion SlopBox Live",
        "Entrar en SlopBox Live", "Entrar a SlopBox Live", "Accedi a SlopBox Live", "SlopBox Live 로그인", "登入 SlopBox Live", "Entrar no SlopBox Live"
    },
    [PORT_L10N_GUIDE_PLAY_ONLINE_DETAIL] = {
        "Play online with this profile", "このプロフィールでオンライン対戦", "Mit diesem Profil online spielen", "Jouer en ligne avec ce profil",
        "Jugar online con este perfil", "Jugar en línea con este perfil", "Gioca online con questo profilo", "이 프로필로 온라인 플레이", "以此設定檔線上遊玩", "Jogar online com este perfil"
    },
    [PORT_L10N_GUIDE_SIGNING_IN] = {
        "Signing in...", "サインイン中...", "Anmeldung läuft...", "Connexion...",
        "Iniciando sesión...", "Iniciando sesión...", "Accesso in corso...", "로그인 중...", "登入中...", "Entrando..."
    },
    [PORT_L10N_GUIDE_SIGNING_IN_LIVE] = {
        "Signing in to SlopBox Live...", "SlopBox Live にサインイン中...", "Anmeldung bei SlopBox Live...", "Connexion à SlopBox Live...",
        "Iniciando sesión en SlopBox Live...", "Iniciando sesión en SlopBox Live...", "Accesso a SlopBox Live...", "SlopBox Live에 로그인 중...", "正在登入 SlopBox Live...", "Entrando no SlopBox Live..."
    },
    [PORT_L10N_GUIDE_LINK_LIVE_ABOUT] = {
        "Link this profile to SlopBox Live to play online with your gamertag.",
        "このプロフィールを SlopBox Live に連携してオンラインでプレイします。",
        "Verknüpfe dieses Profil mit SlopBox Live, um online zu spielen.",
        "Liez ce profil à SlopBox Live pour jouer en ligne avec votre gamertag.",
        "Vincula este perfil a SlopBox Live para jugar online con tu gamertag.",
        "Vincula este perfil a SlopBox Live para jugar en línea con tu gamertag.",
        "Collega questo profilo a SlopBox Live per giocare online col tuo gamertag.",
        "이 프로필을 SlopBox Live에 연결해 게이머태그로 온라인 플레이를 합니다.",
        "將此設定檔連結至 SlopBox Live，以使用玩家代號線上遊玩。",
        "Vincule este perfil ao SlopBox Live para jogar online com sua gamertag."
    },
    [PORT_L10N_GUIDE_CREATE_PROFILE] = {
        "Create Profile", "プロフィール作成", "Profil erstellen", "Créer un profil",
        "Crear perfil", "Crear perfil", "Crea profilo", "프로필 만들기", "建立設定檔", "Criar perfil"
    },
    [PORT_L10N_GUIDE_CREATE_BODY] = {
        "Type a gamertag: letters, digits and spaces, starting with a letter.",
        "ゲーマータグを入力: 英字で始まる英数字とスペースを使用できます。",
        "Gib einen Gamertag ein: Buchstaben, Ziffern und Leerzeichen (Beginn mit Buchstabe).",
        "Saisissez un gamertag : lettres, chiffres et espaces, commençant par une lettre.",
        "Escribe un gamertag: letras, números y espacios, empezando por una letra.",
        "Escribe un gamertag: letras, números y espacios, comenzando con una letra.",
        "Digita un gamertag: lettere, numeri e spazi, iniziando con una lettera.",
        "게이머태그 입력: 영문자로 시작하는 영문자, 숫자, 공백을 사용할 수 있습니다.",
        "輸入玩家代號：可使用字母、數字與空格，且須以字母開頭。",
        "Digite uma gamertag: letras, números e espaços, começando com uma letra."
    },
    [PORT_L10N_GUIDE_CREATE_AND_SIGN_IN] = {
        "Create and Sign In", "作成してサインイン", "Erstellen & Anmelden", "Créer et se connecter",
        "Crear e iniciar sesión", "Crear e iniciar sesión", "Crea e accedi", "만들고 로그인", "建立並登入", "Criar e entrar"
    },
    [PORT_L10N_GUIDE_OFFLINE_ONLY] = {
        "Offline Only", "オフラインのみ", "Nur offline", "Hors ligne uniquement",
        "Solo sin conexión", "Solo sin conexión", "Solo offline", "오프라인 전용", "僅限離線", "Somente offline"
    },
    [PORT_L10N_GUIDE_CREATE_ON_DEVICE] = {
        "Create on this device", "この端末に作成", "Auf diesem Gerät erstellen", "Créer sur cet appareil",
        "Crear en este dispositivo", "Crear en este dispositivo", "Crea su questo dispositivo", "이 기기에 생성", "建立於此裝置", "Criar neste dispositivo"
    },
    [PORT_L10N_GUIDE_SIGN_IN_AS_GUEST] = {
        "Sign in as Guest", "ゲストとしてサインイン", "Als Gast anmelden", "Connexion en tant qu'invité",
        "Iniciar como invitado", "Entrar como invitado", "Accedi come ospite", "게스트로 로그인", "以訪客登入", "Entrar como convidado"
    },
    [PORT_L10N_GUIDE_GUEST_ABOUT_FMT] = {
        "Plays as a guest of %1. Nothing a guest does is saved.",
        "%1 のゲストとしてプレイします。ゲストの進行状況は保存されません。",
        "Spielt als Gast von %1. Fortschritt von Gästen wird nicht gespeichert.",
        "Joue en invité de %1. Rien de ce que fait un invité n'est enregistré.",
        "Juega como invitado de %1. No se guarda ningún progreso del invitado.",
        "Juega como invitado de %1. No se guarda ningún progreso del invitado.",
        "Gioca come ospite di %1. I progressi degli ospiti non vengono salvati.",
        "%1의 게스트로 플레이합니다. 게스트의 기록은 저장되지 않습니다.",
        "以 %1 的訪客身分遊玩。訪客的任何進度均不會儲存。",
        "Joga como convidado de %1. Nada feito por convidados é salvo."
    },
    [PORT_L10N_GUIDE_CHOOSE_ONLINE_TAG] = {
        "Choose an online gamertag", "オンラインタグを選択", "Online-Gamertag wählen", "Choisir un gamertag en ligne",
        "Elige un gamertag online", "Elige un gamertag en línea", "Scegli un gamertag online", "온라인 게이머태그 선택", "選擇線上玩家代號", "Escolha uma gamertag online"
    },
    [PORT_L10N_GUIDE_ONLINE_TAG_BODY] = {
        "This gamertag will be linked to your current profile.",
        "このゲーマータグが現在のプロフィールに連携されます。",
        "Dieser Gamertag wird mit deinem aktuellen Profil verknüpft.",
        "Ce gamertag sera lié à votre profil actuel.",
        "Este gamertag se vinculará a tu perfil actual.",
        "Este gamertag se vinculará a tu perfil actual.",
        "Questo gamertag sarà collegato al tuo profilo attuale.",
        "이 게이머태그가 현재 프로필에 연결됩니다.",
        "此玩家代號將連結至您目前使用的設定檔。",
        "Esta gamertag será vinculada ao seu perfil atual."
    },
    [PORT_L10N_GUIDE_SIGNED_IN_AS_FMT] = {
        "Signed in as %1.", "%1 としてサインインしました。", "Angemeldet als %1.", "Connecté en tant que %1.",
        "Sesión iniciada como %1.", "Sesión iniciada como %1.", "Accesso effettuato come %1.", "%1(으)로 로그인했습니다.", "已登入為 %1。", "Conectado como %1."
    },
    [PORT_L10N_GUIDE_SIGNED_IN_LIVE_AS_FMT] = {
        "Signed in to SlopBox Live as %1.", "SlopBox Live に %1 としてサインインしました。", "Bei SlopBox Live als %1 angemeldet.", "Connecté à SlopBox Live : %1.",
        "Conectado a SlopBox Live como %1.", "Conectado a SlopBox Live como %1.", "Connesso a SlopBox Live come %1.", "%1(으)로 SlopBox Live에 로그인했습니다.", "已以 %1 登入 SlopBox Live。", "Conectado ao SlopBox Live como %1."
    },
    [PORT_L10N_GUIDE_SIGNED_IN_LIVE_TOAST] = {
        "Signed in to SlopBox Live as", "SlopBox Live サインイン", "Bei SlopBox Live angemeldet", "Connecté à SlopBox Live",
        "Conectado a SlopBox Live", "Conectado a SlopBox Live", "Connesso a SlopBox Live", "SlopBox Live 로그인", "已登入 SlopBox Live", "Conectado ao SlopBox Live"
    },
    [PORT_L10N_GUIDE_SIGNED_OUT_FMT] = {
        "%1 signed out.", "%1 がサインアウトしました。", "%1 wurde abgemeldet.", "%1 s'est déconnecté.",
        "%1 cerró sesión.", "%1 cerró sesión.", "%1 si è disconnesso.", "%1 로그아웃됨.", "%1 已登出。", "%1 saiu."
    },
    [PORT_L10N_GUIDE_WHY_OTHER_CTRL] = {
        "That profile is signed in on another controller.",
        "このプロフィールは別のコントローラーでサインイン中です。",
        "Dieses Profil ist an einem anderen Controller angemeldet.",
        "Ce profil est connecté sur une autre manette.",
        "Ese perfil está conectado en otro mando.",
        "Ese perfil está conectado en otro control.",
        "Quel profilo è connesso su un altro controller.",
        "해당 프로필은 다른 컨트롤러에서 로그인되어 있습니다.",
        "此設定檔已在另一個控制器上登入。",
        "Esse perfil está conectado em outro controle."
    },
    [PORT_L10N_GUIDE_WHY_LIVE_REQUIRED] = {
        "A Live server is required to sign in here.",
        "ここでサインインするには Live サーバーが必要です。",
        "Für diese Anmeldung ist ein Live-Server erforderlich.",
        "Un serveur Live est requis pour se connecter ici.",
        "Se requiere un servidor Live para iniciar sesión aquí.",
        "Se requiere un servidor Live para iniciar sesión aquí.",
        "Per accedere qui è necessario un server Live.",
        "여기에서 로그인하려면 Live 서버가 필요합니다.",
        "此處需要 Live 伺服器才能登入。",
        "Um servidor Live é necessário para entrar aqui."
    },
    [PORT_L10N_GUIDE_WHY_NO_MORE_PLAYERS] = {
        "No more players can sign in now.",
        "これ以上プレイヤーはサインインできません。",
        "Derzeit können sich keine weiteren Spieler anmelden.",
        "Aucun autre joueur ne peut se connecter maintenant.",
        "No pueden iniciar sesión más jugadores ahora.",
        "No pueden iniciar sesión más jugadores ahora.",
        "Non possono accedere altri giocatori ora.",
        "지금은 더 이상 플레이어가 로그인할 수 없습니다.",
        "目前無法讓更多玩家登入。",
        "Não é possível conectar mais jogadores agora."
    },
    [PORT_L10N_GUIDE_WHY_NO_ROOM_PROFILE] = {
        "There is no room for another profile.",
        "これ以上プロフィールを作成できません。",
        "Es ist kein Platz für ein weiteres Profil.",
        "Il n'y a plus de place pour un autre profil.",
        "No hay espacio para otro perfil.",
        "No hay espacio para otro perfil.",
        "Non c'è spazio per un altro profilo.",
        "더 이상 프로필을 만들 공간이 없습니다.",
        "已無空間建立更多設定檔。",
        "Não há espaço para outro perfil."
    },
    [PORT_L10N_GUIDE_WHY_GUEST_SPONSOR] = {
        "A guest needs a profile signed in on another controller.",
        "ゲストには別のコントローラーでサインイン済みのプロフィールが必要です。",
        "Ein Gast benötigt ein angemeldetes Profil an einem anderen Controller.",
        "Un invité nécessite un profil connecté sur une autre manette.",
        "Un invitado necesita un perfil conectado en otro mando.",
        "Un invitado necesita un perfil conectado en otro control.",
        "Un ospite richiede un profilo connesso su un altro controller.",
        "게스트는 다른 컨트롤러에 로그인된 프로필이 필요합니다.",
        "訪客需要另一個控制器上已登入的玩家設定檔。",
        "Um convidado precisa de um perfil conectado em outro controle."
    },
    [PORT_L10N_GUIDE_WHY_LIVE_GUEST_SPONSOR] = {
        "A Live guest needs a sponsor signed in to SlopBox Live.",
        "Live ゲストには SlopBox Live にサインイン済みのホストが必要です。",
        "Ein Live-Gast benötigt einen bei SlopBox Live angemeldeten Sponsor.",
        "Un invité Live nécessite un hôte connecté à SlopBox Live.",
        "Un invitado Live necesita un anfitrión conectado a SlopBox Live.",
        "Un invitado Live necesita un anfitrión conectado a SlopBox Live.",
        "Un ospite Live richiede un host connesso a SlopBox Live.",
        "Live 게스트는 SlopBox Live에 로그인된 계정이 필요합니다.",
        "Live 訪客需要已登入 SlopBox Live 的玩家作為主帳號。",
        "Um convidado Live precisa de alguém conectado ao SlopBox Live."
    },
    [PORT_L10N_GUIDE_WHY_SIGN_IN_FIRST] = {
        "Sign in to a profile first.",
        "先にプロフィールでサインインしてください。",
        "Melde dich zuerst mit einem Profil an.",
        "Connectez-vous d'abord à un profil.",
        "Inicia sesión con un perfil primero.",
        "Inicia sesión con un perfil primero.",
        "Accedi prima a un profilo.",
        "먼저 프로필로 로그인하세요.",
        "請先登入玩家設定檔。",
        "Entre em um perfil primeiro."
    },
    [PORT_L10N_GUIDE_WHY_GUESTS_NO_ACH] = {
        "Guests do not earn achievements.",
        "ゲストは実績を解除できません。",
        "Gäste erhalten keine Erfolge.",
        "Les invités ne débloquent pas de succès.",
        "Los invitados no obtienen logros.",
        "Los invitados no obtienen logros.",
        "Gli ospiti non sbloccano obiettivi.",
        "게스트는 도전 과제를 달성할 수 없습니다.",
        "訪客無法獲得成就。",
        "Convidados não ganham conquistas."
    },
    [PORT_L10N_GUIDE_WHY_GAMERTAG_RULES] = {
        "Use 1 to 15 letters, digits or spaces. Start with a letter.",
        "1〜15文字の英数字・スペースを使用してください (先頭は英字)。",
        "1 bis 15 Buchstaben, Ziffern oder Leerzeichen. Beginne mit einem Buchstaben.",
        "Utilisez 1 à 15 lettres, chiffres ou espaces. Commencez par une lettre.",
        "Usa de 1 a 15 letras, números o espacios. Empieza con una letra.",
        "Usa de 1 a 15 letras, números o espacios. Empieza con una letra.",
        "Usa da 1 a 15 lettere, numeri o spazi. Inizia con una lettera.",
        "영문자, 숫자, 공백 1~15자를 사용하세요 (영문자로 시작).",
        "請輸入 1 至 15 個字母、數字或空格，並以字母開頭。",
        "Use de 1 a 15 letras, números ou espaços. Comece com uma letra."
    },
    [PORT_L10N_GUIDE_WHY_CANNOT_CHOOSE] = {
        "That cannot be chosen now.",
        "現在は選択できません。",
        "Das kann jetzt nicht gewählt werden.",
        "Impossible de choisir cela maintenant.",
        "No se puede elegir esto ahora.",
        "No se puede elegir esto ahora.",
        "Impossibile selezionarlo ora.",
        "지금은 선택할 수 없습니다.",
        "目前無法選擇此項目。",
        "Não é possível escolher isso agora."
    },

    // ---- Errors & Live auth ----
    [PORT_L10N_GUIDE_ERR_CANNOT_SIGN_IN] = {
        "Cannot sign in", "サインインできません", "Anmeldung fehlgeschlagen", "Connexion impossible",
        "No se puede iniciar sesión", "No se puede iniciar sesión", "Impossibile accedere", "로그인할 수 없음", "無法登入", "Não foi possível entrar"
    },
    [PORT_L10N_GUIDE_ERR_CANNOT_GUEST] = {
        "Cannot sign in a guest", "ゲストとしてサインインできません", "Gast-Anmeldung fehlgeschlagen", "Connexion invité impossible",
        "No se puede iniciar como invitado", "No se puede entrar como invitado", "Accesso ospite non riuscito", "게스트 로그인 불가", "無法以訪客登入", "Não foi possível entrar como convidado"
    },
    [PORT_L10N_GUIDE_ERR_CANNOT_CREATE] = {
        "Cannot create the profile", "プロフィールを作成できません", "Profil konnte nicht erstellt werden", "Impossible de créer le profil",
        "No se puede crear el perfil", "No se puede crear el perfil", "Impossibile creare il profilo", "프로필을 만들 수 없음", "無法建立設定檔", "Não foi possível criar o perfil"
    },
    [PORT_L10N_GUIDE_ERR_OTHER_CTRL_FMT] = {
        "%1: that profile is signed in on another controller.",
        "%1: そのプロフィールは別のコントローラーでサインイン中です。",
        "%1: Dieses Profil ist an einem anderen Controller angemeldet.",
        "%1 : ce profil est connecté sur une autre manette.",
        "%1: ese perfil está conectado en otro mando.",
        "%1: ese perfil está conectado en otro control.",
        "%1: quel profilo è connesso su un altro controller.",
        "%1: 해당 프로필은 다른 컨트롤러에서 로그인되어 있습니다.",
        "%1：該設定檔已在另一個控制器上登入。",
        "%1: esse perfil está conectado em outro controle."
    },
    [PORT_L10N_GUIDE_ERR_3_GUESTS_FMT] = {
        "%1: that profile has 3 guests already.",
        "%1: そのプロフィールにはすでにゲストが3人います。",
        "%1: Dieses Profil hat bereits 3 Gäste.",
        "%1 : ce profil a déjà 3 invités.",
        "%1: ese perfil ya tiene 3 invitados.",
        "%1: ese perfil ya tiene 3 invitados.",
        "%1: quel profilo ha già 3 ospiti.",
        "%1: 해당 프로필에 이미 게스트가 3명 있습니다.",
        "%1：該設定檔已有 3 名訪客。",
        "%1: esse perfil já tem 3 convidados."
    },
    [PORT_L10N_GUIDE_ERR_MAX_PROFILES_FMT] = {
        "%1: maximum number of local profiles reached.",
        "%1: ローカルプロフィールの上限に達しました。",
        "%1: Maximale Anzahl lokaler Profile erreicht.",
        "%1 : nombre maximal de profils locaux atteint.",
        "%1: número máximo de perfiles locales alcanzado.",
        "%1: número máximo de perfiles locales alcanzado.",
        "%1: numero massimo di profili locali raggiunto.",
        "%1: 로컬 프로필 최대 수에 도달했습니다.",
        "%1：本機設定檔數量已達上限。",
        "%1: número máximo de perfis locais atingido."
    },
    [PORT_L10N_GUIDE_ERR_TAG_EXISTS_FMT] = {
        "%1: a profile has that gamertag already.",
        "%1: そのゲーマータグはすでに存在します。",
        "%1: Ein Profil verwendet diesen Gamertag bereits.",
        "%1 : un profil utilise déjà ce gamertag.",
        "%1: ya existe un perfil con ese gamertag.",
        "%1: ya existe un perfil con ese gamertag.",
        "%1: un profilo usa già quel gamertag.",
        "%1: 해당 게이머태그를 사용하는 프로필이 이미 있습니다.",
        "%1：已有設定檔使用此玩家代號。",
        "%1: um perfil já usa essa gamertag."
    },
    [PORT_L10N_GUIDE_ERR_TAG_INVALID_FMT] = {
        "%1: that gamertag cannot be used.",
        "%1: そのゲーマータグは使用できません。",
        "%1: Dieser Gamertag kann nicht verwendet werden.",
        "%1 : ce gamertag ne peut pas être utilisé.",
        "%1: ese gamertag no se puede usar.",
        "%1: ese gamertag no se puede usar.",
        "%1: quel gamertag non può essere usato.",
        "%1: 해당 게이머태그는 사용할 수 없습니다.",
        "%1：無法使用此玩家代號。",
        "%1: essa gamertag não pode ser usada."
    },
    [PORT_L10N_GUIDE_ERR_NO_SPONSOR_FMT] = {
        "%1: no profile is signed in to sponsor a guest.",
        "%1: ゲストのホストとなるサインイン済みプロフィールがありません。",
        "%1: Kein Profil ist als Sponsor für einen Gast angemeldet.",
        "%1 : aucun profil n'est connecté pour parrainer un invité.",
        "%1: no hay ningún perfil conectado para alojar un invitado.",
        "%1: no hay ningún perfil conectado para alojar un invitado.",
        "%1: nessun profilo connesso può ospitare un ospite.",
        "%1: 게스트를 지원할 로그인된 프로필이 없습니다.",
        "%1：沒有已登入的設定檔可供訪客依附。",
        "%1: nenhum perfil conectado para patrocinar um convidado."
    },
    [PORT_L10N_GUIDE_ERR_CODE_FMT] = {
        "%1 (error %2).", "%1 (エラー %2)。", "%1 (Fehler %2).", "%1 (erreur %2).",
        "%1 (error %2).", "%1 (error %2).", "%1 (errore %2).", "%1 (오류 %2).", "%1 (錯誤 %2)。", "%1 (erro %2)."
    },
    [PORT_L10N_GUIDE_LIVE_TAKEN] = {
        "That gamertag is already taken. Choose another name.",
        "そのゲーマータグは既に使用されています。別の名前を選んでください。",
        "Dieser Gamertag ist bereits vergeben. Wähle einen anderen Namen.",
        "Ce gamertag est déjà pris. Choisissez un autre nom.",
        "Ese gamertag ya está en uso. Elige otro nombre.",
        "Ese gamertag ya está en uso. Elige otro nombre.",
        "Quel gamertag è già in uso. Scegli un altro nome.",
        "이미 사용 중인 게이머태그입니다. 다른 이름을 선택하세요.",
        "此玩家代號已被使用，請選擇其他名稱。",
        "Essa gamertag já está em uso. Escolha outro nome."
    },
    [PORT_L10N_GUIDE_LIVE_INVALID_TAG] = {
        "Enter a SlopBox Live gamertag with 1 to 15 letters, digits or spaces.",
        "1〜15文字の英数字・スペースで SlopBox Live ゲーマータグを入力してください。",
        "Gib einen SlopBox-Live-Gamertag mit 1 bis 15 Buchstaben, Ziffern oder Leerzeichen ein.",
        "Saisissez un gamertag SlopBox Live de 1 à 15 lettres, chiffres ou espaces.",
        "Introduce un gamertag de SlopBox Live de 1 a 15 letras, números o espacios.",
        "Ingresa un gamertag de SlopBox Live de 1 a 15 letras, números o espacios.",
        "Inserisci un gamertag SlopBox Live da 1 a 15 lettere, numeri o spazi.",
        "영문자, 숫자, 공백 1~15자로 SlopBox Live 게이머태그를 입력하세요.",
        "請輸入 1 至 15 個字母、數字或空格的 SlopBox Live 玩家代號。",
        "Digite uma gamertag SlopBox Live com 1 a 15 letras, números ou espaços."
    },
    [PORT_L10N_GUIDE_LIVE_TOKEN_REJECTED] = {
        "The saved Live token was rejected. Retry or choose another profile.",
        "保存された Live トークンが拒否されました。再試行するか別のプロフィールを選んでください。",
        "Das gespeicherte Live-Token wurde abgelehnt. Erneut versuchen oder anderes Profil wählen.",
        "Le jeton Live enregistré a été refusé. Réessayez ou choisissez un autre profil.",
        "El token Live guardado fue rechazado. Reintenta o elige otro perfil.",
        "El token Live guardado fue rechazado. Reintenta o elige otro perfil.",
        "Il token Live salvato è stato rifiutato. Riprova o scegli un altro profilo.",
        "저장된 Live 토큰이 거부되었습니다. 다시 시도하거나 다른 프로필을 선택하세요.",
        "已儲存的 Live 權杖遭拒。請重試或選擇其他設定檔。",
        "O token Live salvo foi rejeitado. Tente novamente ou escolha outro perfil."
    },
    [PORT_L10N_GUIDE_LIVE_RATE_LIMITED] = {
        "Rate limited. Wait a moment and try again.",
        "リクエスト制限中です。しばらく待ってから再試行してください。",
        "Zu viele Anfragen. Bitte kurz warten und erneut versuchen.",
        "Limite atteinte. Patientez un instant puis réessayez.",
        "Demasiadas solicitudes. Espera un momento y vuelve a intentarlo.",
        "Demasiadas solicitudes. Espera un momento y vuelve a intentarlo.",
        "Troppe richieste. Attendi un momento e riprova.",
        "요청이 너무 많습니다. 잠시 후 다시 시도하세요.",
        "要求過於頻繁，請稍候再試。",
        "Muitas tentativas. Aguarde um momento e tente novamente."
    },
    [PORT_L10N_GUIDE_LIVE_UNREACHABLE] = {
        "Could not reach SlopBox Live. Check your connection and try again.",
        "SlopBox Live に接続できませんでした。接続を確認して再試行してください。",
        "SlopBox Live nicht erreichbar. Prüfe deine Verbindung und versuche es erneut.",
        "Impossible de joindre SlopBox Live. Vérifiez votre connexion et réessayez.",
        "No se pudo conectar con SlopBox Live. Comprueba tu conexión y reintenta.",
        "No se pudo conectar con SlopBox Live. Revisa tu conexión e intenta de nuevo.",
        "Impossibile raggiungere SlopBox Live. Controlla la connessione e riprova.",
        "SlopBox Live에 연결할 수 없습니다. 네트워크 연결을 확인 후 다시 시도하세요.",
        "無法連線至 SlopBox Live，請檢查網路連線後重試。",
        "Não foi possível conectar ao SlopBox Live. Verifique sua conexão e tente novamente."
    },
    [PORT_L10N_GUIDE_LIVE_GENERIC_FAIL] = {
        "The SlopBox Live server could not sign you in. Try again later.",
        "SlopBox Live サーバーでサインインできませんでした。後でもう一度お試しください。",
        "Der SlopBox-Live-Server konnte dich nicht anmelden. Später erneut versuchen.",
        "Le serveur SlopBox Live n'a pas pu vous connecter. Réessayez plus tard.",
        "El servidor SlopBox Live no pudo iniciar tu sesión. Inténtalo más tarde.",
        "El servidor SlopBox Live no pudo iniciar tu sesión. Intenta más tarde.",
        "Il server SlopBox Live non ha potuto effettuare l'accesso. Riprova più tardi.",
        "SlopBox Live 서버에 로그인할 수 없습니다. 나중에 다시 시도하세요.",
        "SlopBox Live 伺服器無法為您登入，請稍後再試。",
        "O servidor SlopBox Live não conseguiu conectar você. Tente mais tarde."
    },
    [PORT_L10N_GUIDE_LIVE_TAKEN_PICK_FMT] = {
        "%1 is taken on SlopBox Live. Pick an online gamertag:",
        "%1 は SlopBox Live で使用済みです。オンラインタグを入力してください:",
        "%1 ist auf SlopBox Live vergeben. Wähle einen Online-Gamertag:",
        "%1 est déjà pris sur SlopBox Live. Choisissez un gamertag en ligne :",
        "%1 ya está en uso en SlopBox Live. Elige un gamertag online:",
        "%1 ya está en uso en SlopBox Live. Elige un gamertag en línea:",
        "%1 è già in uso su SlopBox Live. Scegli un gamertag online:",
        "%1은(는) SlopBox Live에서 사용 중입니다. 온라인 게이머태그를 입력하세요:",
        "%1 已在 SlopBox Live 上被使用。請選擇線上玩家代號：",
        "%1 já está em uso no SlopBox Live. Escolha uma gamertag online:"
    },
    [PORT_L10N_GUIDE_LIVE_START_FAIL] = {
        "Could not start SlopBox Live sign-in.",
        "SlopBox Live のサインインを開始できませんでした。",
        "SlopBox-Live-Anmeldung konnte nicht gestartet werden.",
        "Impossible de démarrer la connexion SlopBox Live.",
        "No se pudo iniciar la conexión con SlopBox Live.",
        "No se pudo iniciar la conexión con SlopBox Live.",
        "Impossibile avviare l'accesso a SlopBox Live.",
        "SlopBox Live 로그인을 시작할 수 없습니다.",
        "無法啟動 SlopBox Live 登入程序。",
        "Não foi possível iniciar o login no SlopBox Live."
    },
    [PORT_L10N_GUIDE_LIVE_UNREACHABLE_OFFLINE] = {
        "Could not reach SlopBox Live. Try again or choose Offline Only.",
        "SlopBox Live に接続できません。再試行するか「オフラインのみ」を選んでください。",
        "SlopBox Live nicht erreichbar. Erneut versuchen oder Nur offline wählen.",
        "Impossible de joindre SlopBox Live. Réessayez ou choisissez Hors ligne uniquement.",
        "No se pudo conectar con SlopBox Live. Reintenta o elige Solo sin conexión.",
        "No se pudo conectar con SlopBox Live. Reintenta o elige Solo sin conexión.",
        "Impossibile raggiungere SlopBox Live. Riprova o scegli Solo offline.",
        "SlopBox Live에 연결할 수 없습니다. 다시 시도하거나 오프라인 전용을 선택하세요.",
        "無法連線至 SlopBox Live。請重試或選擇僅限離線。",
        "Não foi possível conectar ao SlopBox Live. Tente novamente ou escolha Somente offline."
    },

    // ---- Lobby codes, Invites, Friends, Blades ----
    [PORT_L10N_GUIDE_SYSTEM_LINK] = {
        "System Link", "システムリンク", "System Link", "Liaison multiconsole",
        "Interconexión", "Interconexión", "System Link", "시스템 연결", "系統連線", "Conexão Xbox"
    },
    [PORT_L10N_GUIDE_LIVE] = {
        "Live", "Live", "Live", "Live", "Live", "Live", "Live", "Live", "Live", "Live"
    },
    [PORT_L10N_GUIDE_ONLINE] = {
        "Online", "オンライン", "Online", "En ligne",
        "En línea", "En línea", "Online", "온라인", "線上", "Online"
    },
    [PORT_L10N_GUIDE_OFFLINE] = {
        "Offline", "オフライン", "Offline", "Hors ligne",
        "Desconectado", "Desconectado", "Offline", "오프라인", "離線", "Offline"
    },
    [PORT_L10N_GUIDE_A_FRIEND] = {
        "A friend", "フレンド", "Ein Freund", "Un ami",
        "Un amigo", "Un amigo", "Un amico", "친구", "一位好友", "Um amigo"
    },
    [PORT_L10N_GUIDE_GAME_INVITE] = {
        "Game Invite", "ゲーム招待", "Spieleinladung", "Invitation de jeu",
        "Invitación de juego", "Invitación de juego", "Invito di gioco", "게임 초대", "遊戲邀請", "Convite de jogo"
    },
    [PORT_L10N_GUIDE_GAME_INVITES_1_FMT] = {
        "%1 game invite", "ゲーム招待 %1件", "%1 Spieleinladung", "%1 invitation de jeu",
        "%1 invitación", "%1 invitación", "%1 invito di gioco", "게임 초대 %1개", "%1 則遊戲邀請", "%1 convite de jogo"
    },
    [PORT_L10N_GUIDE_GAME_INVITES_N_FMT] = {
        "%1 game invites", "ゲーム招待 %1件", "%1 Spieleinladungen", "%1 invitations de jeu",
        "%1 invitaciones", "%1 invitaciones", "%1 inviti di gioco", "게임 초대 %1개", "%1 則遊戲邀請", "%1 convites de jogo"
    },
    [PORT_L10N_GUIDE_COPY_CODE_ABOUT] = {
        "Copies a code that lets a friend join this lobby from their Guide.",
        "フレンドがガイドからこのロビーに参加できるコードをコピーします。",
        "Kopiert einen Code, mit dem Freunde über ihren Guide beitreten können.",
        "Copie un code permettant à un ami de rejoindre ce salon depuis son Guide.",
        "Copia un código para que un amigo se una a esta sala desde su Guía.",
        "Copia un código para que un amigo se una a esta sala desde su Guía.",
        "Copia un codice per far unire un amico a questa sala dalla sua Guida.",
        "친구가 가이드에서 이 로비에 참가할 수 있는 코드를 복사합니다.",
        "複製一組代碼，讓好友可透過指南加入此大廳。",
        "Copia um código para um amigo entrar nesta sala pelo Guia."
    },
    [PORT_L10N_GUIDE_JOIN_CODE_ABOUT] = {
        "Joins a friend's lobby with the code they copied from their Guide.",
        "フレンドがガイドからコピーしたコードでロビーに参加します。",
        "Tritt der Lobby eines Freundes mit dem kopierten Guide-Code bei.",
        "Rejoint le salon d'un ami grâce au code copié depuis son Guide.",
        "Se une a la sala de un amigo con el código copiado desde su Guía.",
        "Se une a la sala de un amigo con el código copiado desde su Guía.",
        "Si unisce alla sala di un amico con il codice copiato dalla sua Guida.",
        "친구가 가이드에서 복사한 코드로 로비에 참가합니다.",
        "使用好友從指南複製的代碼加入對方的大廳。",
        "Entra na sala de um amigo usando o código copiado do Guia."
    },
    [PORT_L10N_GUIDE_OPEN_INVITE_ABOUT] = {
        "Opens the invite to accept or decline it.",
        "招待を開いて承認または辞退します。",
        "Öffnet die Einladung zum Annehmen oder Ablehnen.",
        "Ouvre l'invitation pour l'accepter ou la refuser.",
        "Abre la invitación para aceptarla o rechazarla.",
        "Abre la invitación para aceptarla o rechazarla.",
        "Apre l'invito per accettarlo o rifiutarlo.",
        "초대를 열어 수락하거나 거절합니다.",
        "開啟邀請以接受或拒絕。",
        "Abre o convite para aceitar ou recusar."
    },
    [PORT_L10N_GUIDE_LOBBY_CODE] = {
        "Lobby Code", "ロビーコード", "Lobby-Code", "Code du salon",
        "Código de sala", "Código de sala", "Codice sala", "로비 코드", "大廳代碼", "Código da sala"
    },
    [PORT_L10N_GUIDE_COPY_TO_CLIPBOARD] = {
        "Copy to Clipboard", "クリップボードにコピー", "In Zwischenablage kopieren", "Copier dans le presse-papiers",
        "Copiar al portapapeles", "Copiar al portapapeles", "Copia negli appunti", "클립보드에 복사", "複製到剪貼簿", "Copiar para área transf."
    },
    [PORT_L10N_GUIDE_MAKING_CODE] = {
        "The lobby code is being made.", "ロビーコードを作成中...", "Lobby-Code wird erstellt...", "Création du code du salon...",
        "Creando código de sala...", "Creando código de sala...", "Creazione codice sala...", "로비 코드를 생성 중입니다.", "正在產生大廳代碼...", "Gerando código da sala..."
    },
    [PORT_L10N_GUIDE_LOBBY_CODE_BODY_LIVE] = {
        "A friend enters this code in their Guide (Join by Lobby Code) to join your Live lobby.",
        "フレンドがガイドの「ロビーコードで参加」にこのコードを入力すると Live ロビーに参加できます。",
        "Ein Freund gibt diesen Code im Guide (Mit Lobby-Code beitreten) für deine Live-Lobby ein.",
        "Un ami saisit ce code dans son Guide (Rejoindre par code) pour rejoindre votre salon Live.",
        "Un amigo introduce este código en su Guía (Unirse por código) para entrar en tu sala Live.",
        "Un amigo ingresa este código en su Guía (Unirse por código) para entrar a tu sala Live.",
        "Un amico inserisce questo codice nella Guida (Unisciti con codice) per entrare nella sala Live.",
        "친구가 가이드(로비 코드로 참가)에 이 코드를 입력하면 Live 로비에 참가할 수 있습니다.",
        "好友在指南中輸入此代碼 (以大廳代碼加入)，即可加入您的 Live 大廳。",
        "Um amigo digita este código no Guia (Entrar por código) para entrar na sua sala Live."
    },
    [PORT_L10N_GUIDE_LOBBY_CODE_BODY_LAN] = {
        "A friend enters this code in their Guide (Join by Lobby Code) to join your System Link lobby.",
        "フレンドがガイドの「ロビーコードで参加」にこのコードを入力するとシステムリンクロビーに参加できます。",
        "Ein Freund gibt diesen Code im Guide (Mit Lobby-Code beitreten) für deine System-Link-Lobby ein.",
        "Un ami saisit ce code dans son Guide (Rejoindre par code) pour rejoindre votre salon multiconsole.",
        "Un amigo introduce este código en su Guía (Unirse por código) para entrar en tu sala Interconexión.",
        "Un amigo ingresa este código en su Guía (Unirse por código) para entrar a tu sala Interconexión.",
        "Un amico inserisce questo codice nella Guida (Unisciti con codice) per entrare nella sala System Link.",
        "친구가 가이드(로비 코드로 참가)에 이 코드를 입력하면 시스템 연결 로비에 참가할 수 있습니다.",
        "好友在指南中輸入此代碼 (以大廳代碼加入)，即可加入您的系統連線大廳。",
        "Um amigo digita este código no Guia (Entrar por código) para entrar na sua sala Conexão Xbox."
    },
    [PORT_L10N_GUIDE_JOIN_LOBBY] = {
        "Join Lobby", "ロビーに参加", "Lobby beitreten", "Rejoindre le salon",
        "Unirse a sala", "Unirse a la sala", "Unisciti alla sala", "로비 참가", "加入大廳", "Entrar na sala"
    },
    [PORT_L10N_GUIDE_JOIN_CODE_BODY] = {
        "Paste (Ctrl+V) or type the lobby code a friend copied from their Guide.",
        "フレンドがガイドからコピーしたロビーコードを貼り付け (Ctrl+V) または入力してください。",
        "Füge den Lobby-Code eines Freundes ein (Strg+V) oder tippe ihn ein.",
        "Collez (Ctrl+V) ou saisissez le code du salon copié par un ami depuis son Guide.",
        "Pega (Ctrl+V) o escribe el código de sala que un amigo copió desde su Guía.",
        "Pega (Ctrl+V) o escribe el código de sala que un amigo copió desde su Guía.",
        "Incolla (Ctrl+V) o digita il codice sala copiato da un amico dalla sua Guida.",
        "친구가 가이드에서 복사한 로비 코드를 붙여넣기(Ctrl+V)하거나 입력하세요.",
        "貼上 (Ctrl+V) 或輸入好友從指南複製的大廳代碼。",
        "Cole (Ctrl+V) ou digite o código da sala que um amigo copiou do Guia."
    },
    [PORT_L10N_GUIDE_FRIEND_LIVE_LOBBY_FMT] = {
        "%1's Live lobby.", "%1 の Live ロビー。", "Live-Lobby von %1.", "Salon Live de %1.",
        "Sala Live de %1.", "Sala Live de %1.", "Sala Live di %1.", "%1의 Live 로비.", "%1 的 Live 大廳。", "Sala Live de %1."
    },
    [PORT_L10N_GUIDE_FRIEND_LAN_LOBBY_FMT] = {
        "%1's System Link lobby.", "%1 のシステムリンクロビー。", "System-Link-Lobby von %1.", "Salon multiconsole de %1.",
        "Sala Interconexión de %1.", "Sala Interconexión de %1.", "Sala System Link di %1.", "%1의 시스템 연결 로비.", "%1 的系統連線大廳。", "Sala Conexão Xbox de %1."
    },
    [PORT_L10N_GUIDE_PASTE_ABOUT] = {
        "Puts the clipboard's text in the field.", "クリップボードのテキストを入力欄に入れます。", "Fügt den Text aus der Zwischenablage ein.", "Colle le texte du presse-papiers dans le champ.",
        "Inserta el texto del portapapeles en el campo.", "Inserta el texto del portapapeles en el campo.", "Inserisce il testo dagli appunti nel campo.", "클립보드의 텍스트를 입력란에 붙여넣습니다.", "將剪貼簿文字貼入欄位。", "Coloca o texto da área de transferência no campo."
    },
    [PORT_L10N_GUIDE_ACCEPT] = {
        "Accept", "承認", "Annehmen", "Accepter",
        "Aceptar", "Aceptar", "Accetta", "수락", "接受", "Aceitar"
    },
    [PORT_L10N_GUIDE_ACCEPT_ABOUT] = {
        "Joins their lobby.", "相手のロビーに参加します。", "Tritt der Lobby bei.", "Rejoint son salon.",
        "Se une a su sala.", "Se une a su sala.", "Entra nella sua sala.", "상대 로비에 참가합니다.", "加入對方的大廳。", "Entra na sala."
    },
    [PORT_L10N_GUIDE_DECLINE] = {
        "Decline", "辞退", "Ablehnen", "Refuser",
        "Rechazar", "Rechazar", "Rifiuta", "거절", "拒絕", "Recusar"
    },
    [PORT_L10N_GUIDE_INVITE_BODY_LIVE_FMT] = {
        "%1 invited you to play Halo 3 in their Live lobby.",
        "%1 から Live ロビーでの Halo 3 への招待が届いています。",
        "%1 hat dich zu Halo 3 in eine Live-Lobby eingeladen.",
        "%1 vous invite à jouer à Halo 3 dans son salon Live.",
        "%1 te invitó a jugar a Halo 3 en su sala Live.",
        "%1 te invitó a jugar Halo 3 en su sala Live.",
        "%1 ti ha invitato a giocare a Halo 3 nella sua sala Live.",
        "%1님이 Live 로비에서 Halo 3을(를) 함께 플레이하도록 초대했습니다.",
        "%1 邀請您加入其 Live 大廳遊玩 Halo 3。",
        "%1 convidou você para jogar Halo 3 na sala Live."
    },
    [PORT_L10N_GUIDE_INVITE_BODY_LAN_FMT] = {
        "%1 invited you to play Halo 3 in their System Link lobby.",
        "%1 からシステムリンクロビーでの Halo 3 への招待が届いています。",
        "%1 hat dich zu Halo 3 in eine System-Link-Lobby eingeladen.",
        "%1 vous invite à jouer à Halo 3 dans son salon multiconsole.",
        "%1 te invitó a jugar a Halo 3 en su sala Interconexión.",
        "%1 te invitó a jugar Halo 3 en su sala Interconexión.",
        "%1 ti ha invitato a giocare a Halo 3 nella sua sala System Link.",
        "%1님이 시스템 연결 로비에서 Halo 3을(를) 함께 플레이하도록 초대했습니다.",
        "%1 邀請您加入其系統連線大廳遊玩 Halo 3。",
        "%1 convidou você para jogar Halo 3 na sala Conexão Xbox."
    },
    [PORT_L10N_GUIDE_FRIEND_ONLINE_BODY] = {
        "Online. An invite takes them to the lobby you are in.",
        "オンライン。招待すると今いるロビーへ参加できます。",
        "Online. Eine Einladung holt sie in deine aktuelle Lobby.",
        "En ligne. Une invitation les amène dans votre salon actuel.",
        "En línea. Una invitación los llevará a la sala en la que estás.",
        "En línea. Una invitación los llevará a la sala en la que estás.",
        "Online. Un invito li porterà nella sala in cui ti trovi.",
        "온라인. 초대하면 현재 있는 로비로 참가할 수 있습니다.",
        "線上。發送邀請即可帶對方加入您目前的大廳。",
        "Online. Um convite traz a pessoa para a sala em que você está."
    },
    [PORT_L10N_GUIDE_FRIEND_OFFLINE_BODY] = {
        "Offline. An invite takes them to the lobby you are in.",
        "オフライン。招待すると今いるロビーへ参加できます。",
        "Offline. Eine Einladung holt sie in deine aktuelle Lobby.",
        "Hors ligne. Une invitation les amène dans votre salon actuel.",
        "Desconectado. Una invitación los llevará a la sala en la que estás.",
        "Desconectado. Una invitación los llevará a la sala en la que estás.",
        "Offline. Un invito li porterà nella sala in cui ti trovi.",
        "오프라인. 초대하면 현재 있는 로비로 참가할 수 있습니다.",
        "離線。發送邀請即可帶對方加入您目前的大廳。",
        "Offline. Um convite traz a pessoa para a sala em que você está."
    },
    [PORT_L10N_GUIDE_INVITE_DECLINED] = {
        "Invite declined.", "招待を辞退しました。", "Einladung abgelehnt.", "Invitation refusée.",
        "Invitación rechazada.", "Invitación rechazada.", "Invito rifiutato.", "초대를 거절했습니다.", "已拒絕邀請。", "Convite recusado."
    },
    [PORT_L10N_GUIDE_INVITE_SENT_FMT] = {
        "Invite sent to %1.", "%1 に招待を送信しました。", "Einladung an %1 gesendet.", "Invitation envoyée à %1.",
        "Invitación enviada a %1.", "Invitación enviada a %1.", "Invito inviato a %1.", "%1님에게 초대를 보냈습니다.", "已傳送邀請給 %1。", "Convite enviado para %1."
    },
    [PORT_L10N_GUIDE_INVITE_UNSUPPORTED] = {
        "This Live server delivers no game invites: share a lobby code instead.",
        "この Live サーバーはゲーム招待に対応していません。代わりにロビーコードを共有してください。",
        "Dieser Live-Server liefert keine Einladungen: teile stattdessen einen Lobby-Code.",
        "Ce serveur Live ne gère pas les invitations : partagez plutôt un code de salon.",
        "Este servidor Live no envía invitaciones: comparte un código de sala.",
        "Este servidor Live no envía invitaciones: comparte un código de sala.",
        "Questo server Live non invia inviti: condividi invece un codice sala.",
        "이 Live 서버는 게임 초대를 지원하지 않습니다. 대신 로비 코드를 공유하세요.",
        "此 Live 伺服器不支援遊戲邀請，請改為分享大廳代碼。",
        "Este servidor Live não envia convites: compartilhe um código da sala."
    },
    [PORT_L10N_GUIDE_INVITE_UNREACHED] = {
        "The invite could not be sent: the Live server could not be reached.",
        "招待を送信できませんでした: Live サーバーに接続できません。",
        "Einladung konnte nicht gesendet werden: Live-Server nicht erreichbar.",
        "Impossible d'envoyer l'invitation : serveur Live injoignable.",
        "No se pudo enviar la invitación: no se pudo alcanzar el servidor Live.",
        "No se pudo enviar la invitación: no se pudo alcanzar el servidor Live.",
        "Impossibile inviare l'invito: server Live non raggiungibile.",
        "초대를 보낼 수 없습니다: Live 서버에 연결할 수 없습니다.",
        "無法傳送邀請：無法連線至 Live 伺服器。",
        "Não foi possível enviar o convite: servidor Live inacessível."
    },
    [PORT_L10N_GUIDE_COPIED_CLIPBOARD] = {
        "Copied to the clipboard.", "クリップボードにコピーしました。", "In die Zwischenablage kopiert.", "Copié dans le presse-papiers.",
        "Copiado al portapapeles.", "Copiado al portapapeles.", "Copiato negli appunti.", "클립보드에 복사되었습니다.", "已複製到剪貼簿。", "Copiado para a área de transferência."
    },
    [PORT_L10N_GUIDE_NO_CLIPBOARD] = {
        "This PC has no clipboard to copy to: share the code shown.",
        "クリップボードにコピーできません。表示中のコードを共有してください。",
        "Kein Zugriff auf die Zwischenablage: teile den angezeigten Code.",
        "Aucun presse-papiers disponible : partagez le code affiché.",
        "No hay portapapeles disponible: comparte el código mostrado.",
        "No hay portapapeles disponible: comparte el código mostrado.",
        "Nessun accesso agli appunti: condividi il codice mostrato.",
        "클립보드를 사용할 수 없습니다: 표시된 코드를 공유하세요.",
        "此電腦無法使用剪貼簿，請直接分享顯示的代碼。",
        "Sem área de transferência disponível: compartilhe o código exibido."
    },
    [PORT_L10N_GUIDE_CLIP_NO_CODE] = {
        "The clipboard holds no lobby code.", "クリップボードにロビーコードがありません。", "Die Zwischenablage enthält keinen Lobby-Code.", "Le presse-papiers ne contient aucun code de salon.",
        "El portapapeles no contiene ningún código de sala.", "El portapapeles no contiene ningún código de sala.", "Gli appunti non contengono un codice sala.", "클립보드에 로비 코드가 없습니다.", "剪貼簿中沒有大廳代碼。", "A área de transferência não contém um código da sala."
    },
    [PORT_L10N_GUIDE_CLIP_NO_TAG] = {
        "The clipboard holds no gamertag.", "クリップボードにゲーマータグがありません。", "Die Zwischenablage enthält keinen Gamertag.", "Le presse-papiers ne contient aucun gamertag.",
        "El portapapeles no contiene ningún gamertag.", "El portapapeles no contiene ningún gamertag.", "Gli appunti non contengono un gamertag.", "클립보드에 게이머태그가 없습니다.", "剪貼簿中沒有玩家代號。", "A área de transferência não contém uma gamertag."
    },
    [PORT_L10N_GUIDE_CLIP_EMPTY] = {
        "The clipboard is empty.", "クリップボードは空です。", "Die Zwischenablage ist leer.", "Le presse-papiers est vide.",
        "El portapapeles está vacío.", "El portapapeles está vacío.", "Gli appunti sono vuoti.", "클립보드가 비어 있습니다.", "剪貼簿是空的。", "A área de transferência está vazia."
    },

    // ---- Blades: Achievements, Friends, Messages, Gamercard, Review, Storage, Keyboard ----
    [PORT_L10N_GUIDE_READING_ACH] = {
        "Reading achievements...", "実績を読み込み中...", "Erfolge werden geladen...", "Chargement des succès...",
        "Cargando logros...", "Cargando logros...", "Caricamento obiettivi...", "도전 과제를 불러오는 중...", "正在讀取成就...", "Carregando conquistas..."
    },
    [PORT_L10N_GUIDE_NO_ACH] = {
        "This game's achievements are not available.", "このゲームの実績は利用できません。", "Die Erfolge dieses Spiels sind nicht verfügbar.", "Les succès de ce jeu ne sont pas disponibles.",
        "Los logros de este juego no están disponibles.", "Los logros de este juego no están disponibles.", "Gli obiettivi di questo gioco non sono disponibili.", "이 게임의 도전 과제를 사용할 수 없습니다.", "此遊戲的成就無法使用。", "As conquistas deste jogo não estão disponíveis."
    },
    [PORT_L10N_GUIDE_ACH_SUMMARY_FMT] = {
        "%1 of %2 achievements unlocked, %3 of %4 G",
        "実績 %1 / %2 解除済み、%3 / %4 G",
        "%1 von %2 Erfolgen freigeschaltet, %3 von %4 G",
        "%1 sur %2 succès débloqués, %3 sur %4 G",
        "%1 de %2 logros desbloqueados, %3 de %4 G",
        "%1 de %2 logros desbloqueados, %3 de %4 G",
        "%1 di %2 obiettivi sbloccati, %3 di %4 G",
        "도전 과제 %1 / %2 달성, %3 / %4 G",
        "已解除鎖定 %1 / %2 項成就，%3 / %4 G",
        "%1 de %2 conquistas desbloqueadas, %3 de %4 G"
    },
    [PORT_L10N_GUIDE_UNLOCKED_PREFIX] = {
        "Unlocked. ", "解除済み。 ", "Freigeschaltet. ", "Débloqué. ",
        "Desbloqueado. ", "Desbloqueado. ", "Sbloccato. ", "달성함. ", "已解除鎖定。", "Desbloqueada. "
    },
    [PORT_L10N_GUIDE_LOCKED_PREFIX] = {
        "Locked. ", "未解除。 ", "Gesperrt. ", "Verrouillé. ",
        "Bloqueado. ", "Bloqueado. ", "Bloccato. ", "잠김. ", "未解除鎖定。", "Bloqueada. "
    },
    [PORT_L10N_GUIDE_ACH_UNLOCKED_TOAST] = {
        "Achievement Unlocked", "実績のロックを解除", "Erfolg freigeschaltet", "Succès débloqué",
        "Logro desbloqueado", "Logro desbloqueado", "Obiettivo sbloccato", "도전 과제 달성", "已解除成就鎖定", "Conquista desbloqueada"
    },
    [PORT_L10N_GUIDE_FRIENDS_NEED_LIVE] = {
        "Friends need a Live server. Share your lobby with a lobby code instead: it needs no server.",
        "フレンド機能には Live サーバーが必要です。サーバー不要のロビーコードで共有できます。",
        "Freunde erfordern einen Live-Server. Teile stattdessen einen Lobby-Code ohne Server.",
        "Les amis nécessitent un serveur Live. Partagez plutôt un code de salon sans serveur.",
        "Los amigos requieren un servidor Live. Comparte tu sala con un código de sala sin servidor.",
        "Los amigos requieren un servidor Live. Comparte tu sala con un código de sala sin servidor.",
        "Gli amici richiedono un server Live. Condividi la sala con un codice sala senza server.",
        "친구 기능에는 Live 서버가 필요합니다. 서버 없이 로비 코드로 로비를 공유하세요.",
        "好友功能需要 Live 伺服器。您可以改用不需伺服器的大廳代碼分享大廳。",
        "Amigos exigem um servidor Live. Compartilhe sua sala com um código da sala sem servidor."
    },
    [PORT_L10N_GUIDE_FRIENDS_NO_LIST] = {
        "This Live server keeps no friends list. Share your lobby with a lobby code instead: it needs no server.",
        "この Live サーバーにはフレンドリストがありません。代わりにロビーコードを共有してください。",
        "Dieser Live-Server führt keine Freundesliste. Teile stattdessen einen Lobby-Code.",
        "Ce serveur Live ne gère pas de liste d'amis. Partagez plutôt un code de salon.",
        "Este servidor Live no tiene lista de amigos. Comparte tu sala con un código de sala.",
        "Este servidor Live no tiene lista de amigos. Comparte tu sala con un código de sala.",
        "Questo server Live non mantiene una lista amici. Condividi invece un codice sala.",
        "이 Live 서버는 친구 목록을 지원하지 않습니다. 대신 로비 코드를 공유하세요.",
        "此 Live 伺服器未提供好友清單，請改用大廳代碼分享大廳。",
        "Este servidor Live não possui lista de amigos. Compartilhe sua sala com um código da sala."
    },
    [PORT_L10N_GUIDE_FRIENDS_UNREACHED] = {
        "The Live server could not be reached. Share your lobby with a lobby code instead: it needs no server.",
        "Live サーバーに接続できませんでした。サーバー不要のロビーコードで共有できます。",
        "Live-Server nicht erreichbar. Teile stattdessen einen Lobby-Code ohne Server.",
        "Serveur Live injoignable. Partagez plutôt votre salon avec un code de salon.",
        "No se pudo conectar con el servidor Live. Comparte tu sala con un código de sala.",
        "No se pudo conectar con el servidor Live. Comparte tu sala con un código de sala.",
        "Server Live non raggiungibile. Condividi invece la sala con un codice sala.",
        "Live 서버에 연결할 수 없습니다. 대신 서버가 필요 없는 로비 코드를 공유하세요.",
        "無法連線至 Live 伺服器。您可以改用不需伺服器的大廳代碼分享大廳。",
        "Servidor Live inacessível. Compartilhe sua sala com um código da sala."
    },
    [PORT_L10N_GUIDE_READING_FRIENDS] = {
        "Reading friends...", "フレンドを読み込み中...", "Freunde werden geladen...", "Chargement des amis...",
        "Cargando amigos...", "Cargando amigos...", "Caricamento amici...", "친구 목록을 불러오는 중...", "正在讀取好友...", "Carregando amigos..."
    },
    [PORT_L10N_GUIDE_NO_FRIENDS] = {
        "No friends yet. Share your lobby with a lobby code instead: it needs no server.",
        "フレンドがまだいません。サーバー不要のロビーコードでロビーを共有できます。",
        "Noch keine Freunde. Teile deine Lobby stattdessen mit einem Lobby-Code.",
        "Aucun ami pour l'instant. Partagez votre salon avec un code de salon.",
        "Aún no tienes amigos. Comparte tu sala con un código de sala.",
        "Aún no tienes amigos. Comparte tu sala con un código de sala.",
        "Ancora nessun amico. Condividi la sala con un codice sala.",
        "아직 친구가 없습니다. 대신 로비 코드로 로비를 공유하세요.",
        "尚無好友。您可以改用大廳代碼分享大廳。",
        "Ainda sem amigos. Compartilhe sua sala com um código da sala."
    },
    [PORT_L10N_GUIDE_CHOOSE_FRIEND] = {
        "Choose a friend to invite to your lobby.", "ロビーに招待するフレンドを選んでください。", "Wähle einen Freund für die Lobby-Einladung.", "Choisissez un ami à inviter dans votre salon.",
        "Elige un amigo para invitar a tu sala.", "Elige un amigo para invitar a tu sala.", "Scegli un amico da invitare nella tua sala.", "로비에 초대할 친구를 선택하세요.", "選擇要邀請加入大廳的好友。", "Escolha um amigo para convidar para sua sala."
    },
    [PORT_L10N_GUIDE_MESSAGES_1_FMT] = {
        "%1 game invite. Choose one to accept or decline it.",
        "ゲーム招待 %1件。選んで承認または辞退できます。",
        "%1 Spieleinladung. Wähle eine aus, um anzunehmen oder abzulehnen.",
        "%1 invitation de jeu. Sélectionnez-la pour accepter ou refuser.",
        "%1 invitación de juego. Elígela para aceptarla o rechazarla.",
        "%1 invitación de juego. Elígela para aceptarla o rechazarla.",
        "%1 invito di gioco. Selezionalo per accettare o rifiutare.",
        "게임 초대 %1개. 선택하여 수락하거나 거절하세요.",
        "%1 則遊戲邀請。選取以接受或拒絕。",
        "%1 convite de jogo. Selecione para aceitar ou recusar."
    },
    [PORT_L10N_GUIDE_MESSAGES_N_FMT] = {
        "%1 game invites. Choose one to accept or decline it.",
        "ゲーム招待 %1件。選んで承認または辞退できます。",
        "%1 Spieleinladungen. Wähle eine aus, um anzunehmen oder abzulehnen.",
        "%1 invitations de jeu. Sélectionnez-en une pour accepter ou refuser.",
        "%1 invitaciones de juego. Elige una para aceptarla o rechazarla.",
        "%1 invitaciones de juego. Elige una para aceptarla o rechazarla.",
        "%1 inviti di gioco. Selezionane uno per accettare o rifiutare.",
        "게임 초대 %1개. 하나를 선택하여 수락하거나 거절하세요.",
        "%1 則遊戲邀請。選取任一項目以接受或拒絕。",
        "%1 convites de jogo. Selecione um para aceitar ou recusar."
    },
    [PORT_L10N_GUIDE_NO_MESSAGES_LIVE] = {
        "No messages. Game invites from your friends arrive here.",
        "メッセージはありません。フレンドからのゲーム招待はここに届きます。",
        "Keine Nachrichten. Spieleinladungen deiner Freunde erscheinen hier.",
        "Aucun message. Les invitations de vos amis apparaissent ici.",
        "Sin mensajes. Las invitaciones de tus amigos llegan aquí.",
        "Sin mensajes. Las invitaciones de tus amigos llegan aquí.",
        "Nessun messaggio. Gli inviti dei tuoi amici arrivano qui.",
        "메시지가 없습니다. 친구들의 게임 초대가 여기에 도착합니다.",
        "沒有訊息。好友傳來的遊戲邀請會顯示於此。",
        "Nenhuma mensagem. Convites de jogo de seus amigos chegam aqui."
    },
    [PORT_L10N_GUIDE_NO_MESSAGES_NO_INV] = {
        "No messages. This Live server delivers no game invites.\nA lobby code needs no server: Guide > Join by Lobby Code.",
        "メッセージはありません。この Live サーバーは招待に非対応です。\nロビーコードはサーバー不要です: ガイド > ロビーコードで参加。",
        "Keine Nachrichten. Dieser Live-Server liefert keine Einladungen.\nLobby-Codes brauchen keinen Server: Guide > Mit Lobby-Code beitreten.",
        "Aucun message. Ce serveur Live ne livre pas d'invitations.\nUn code de salon ne nécessite pas de serveur : Guide > Rejoindre par code.",
        "Sin mensajes. Este servidor Live no entrega invitaciones.\nLos códigos de sala no necesitan servidor: Guía > Unirse por código.",
        "Sin mensajes. Este servidor Live no entrega invitaciones.\nLos códigos de sala no necesitan servidor: Guía > Unirse por código.",
        "Nessun messaggio. Questo server Live non consegna inviti.\nUn codice sala non richiede server: Guida > Unisciti con codice.",
        "메시지가 없습니다. 이 Live 서버는 게임 초대를 지원하지 않습니다.\n로비 코드는 서버가 필요 없습니다: 가이드 > 로비 코드로 참가.",
        "沒有訊息。此 Live 伺服器不提供遊戲邀請。\n大廳代碼不需伺服器：指南 > 以大廳代碼加入。",
        "Nenhuma mensagem. Este servidor Live não entrega convites.\nCódigos da sala não precisam de servidor: Guia > Entrar por código."
    },
    [PORT_L10N_GUIDE_NO_MESSAGES_OFFLINE] = {
        "No messages. Game invites arrive here when signed in to Live.\nA lobby code needs no server: Guide > Join by Lobby Code.",
        "メッセージはありません。Live サインイン時に招待がここに届きます。\nロビーコードはサーバー不要です: ガイド > ロビーコードで参加。",
        "Keine Nachrichten. Einladungen erscheinen hier, wenn du bei Live angemeldet bist.\nLobby-Codes brauchen keinen Server: Guide > Mit Lobby-Code beitreten.",
        "Aucun message. Les invitations arrivent ici une fois connecté à Live.\nUn code de salon ne nécessite pas de serveur : Guide > Rejoindre par code.",
        "Sin mensajes. Las invitaciones llegan aquí al iniciar sesión en Live.\nLos códigos de sala no necesitan servidor: Guía > Unirse por código.",
        "Sin mensajes. Las invitaciones llegan aquí al iniciar sesión en Live.\nLos códigos de sala no necesitan servidor: Guía > Unirse por código.",
        "Nessun messaggio. Gli inviti arrivano qui quando sei connesso a Live.\nUn codice sala non richiede server: Guida > Unisciti con codice.",
        "메시지가 없습니다. Live에 로그인하면 게임 초대가 여기에 도착합니다.\n로비 코드는 서버가 필요 없습니다: 가이드 > 로비 코드로 참가.",
        "沒有訊息。登入 Live 後遊戲邀請會顯示於此。\n大廳代碼不需伺服器：指南 > 以大廳代碼加入。",
        "Nenhuma mensagem. Convites chegam aqui ao entrar no Live.\nCódigos da sala não precisam de servidor: Guia > Entrar por código."
    },
    [PORT_L10N_GUIDE_NO_RECENT_PLAYERS] = {
        "No recent players.", "最近のプレイヤーはいません。", "Keine letzten Spieler.", "Aucun joueur récent.",
        "No hay jugadores recientes.", "No hay jugadores recientes.", "Nessun giocatore recente.", "최근 플레이어가 없습니다.", "沒有最近的玩家。", "Nenhum jogador recente."
    },
    [PORT_L10N_GUIDE_NO_COMPOSE] = {
        "Sending messages is not available.", "メッセージの送信は利用できません。", "Nachrichten senden ist nicht verfügbar.", "L'envoi de messages n'est pas disponible.",
        "El envío de mensajes no está disponible.", "El envío de mensajes no está disponible.", "L'invio di messaggi non è disponibile.", "메시지 보내기를 사용할 수 없습니다.", "無法使用傳送訊息功能。", "O envio de mensagens não está disponível."
    },
    [PORT_L10N_GUIDE_NO_FRIEND_REQ] = {
        "Friend requests are not available.", "フレンド依頼は利用できません。", "Freundschaftsanfragen sind nicht verfügbar.", "Les demandes d'ami ne sont pas disponibles.",
        "Las solicitudes de amigo no están disponibles.", "Las solicitudes de amigo no están disponibles.", "Le richieste amico non sono disponibili.", "친구 요청을 사용할 수 없습니다.", "無法使用好友邀請功能。", "Pedidos de amizade não estão disponíveis."
    },
    [PORT_L10N_GUIDE_UNKNOWN_GAMER] = {
        "Unknown gamer", "不明なプレイヤー", "Unbekannter Spieler", "Joueur inconnu",
        "Jugador desconocido", "Jugador desconocido", "Giocatore sconosciuto", "알 수 없는 플레이어", "未知玩家", "Jogador desconhecido"
    },
    [PORT_L10N_GUIDE_GAMERTAG_FMT] = {
        "Gamertag: %1", "ゲーマータグ: %1", "Gamertag: %1", "Gamertag : %1",
        "Gamertag: %1", "Gamertag: %1", "Gamertag: %1", "게이머태그: %1", "玩家代號：%1", "Gamertag: %1"
    },
    [PORT_L10N_GUIDE_GAMERSCORE_FMT] = {
        "\nGamerscore: %1 G", "\nゲーマースコア: %1 G", "\nGamerscore: %1 G", "\nScore du joueur : %1 G",
        "\nPuntuación: %1 G", "\nPuntuación: %1 G", "\nPunteggio giocatore: %1 G", "\n게이머 점수: %1 G", "\n玩家分數：%1 G", "\nGamerscore: %1 G"
    },
    [PORT_L10N_GUIDE_GAMERCARD_ONLINE_ONLY] = {
        "\nThis gamer's card is kept online and is not available here.",
        "\nこのプレイヤーのカードはオンライン専用のためここでは表示できません。",
        "\nDiese Spielerkarte wird online gespeichert und ist hier nicht verfügbar.",
        "\nCette carte de joueur est conservée en ligne et indisponible ici.",
        "\nLa tarjeta de este jugador se guarda en línea y no está disponible aquí.",
        "\nLa tarjeta de este jugador se guarda en línea y no está disponible aquí.",
        "\nLa scheda di questo giocatore è online e non è disponibile qui.",
        "\n이 플레이어의 카드는 온라인에 보관되어 여기에서 볼 수 없습니다.",
        "\n此玩家的資訊卡僅存於線上，無法於此檢視。",
        "\nO cartão deste jogador fica online e não está disponível aqui."
    },
    [PORT_L10N_GUIDE_REVIEW_PROMPT] = {
        "\nHow was playing with this gamer?",
        "\nこのプレイヤーとのプレイはどうでしたか?",
        "\nWie war das Spielen mit diesem Spieler?",
        "\nComment s'est passée la partie avec ce joueur ?",
        "\n¿Qué tal fue jugar con este jugador?",
        "\n¿Qué tal estuvo jugar con este jugador?",
        "\nCom'è stato giocare con questo giocatore?",
        "\n이 플레이어와 함께한 게임은 어땠나요?",
        "\n與這位玩家遊玩的體驗如何？",
        "\nComo foi jogar com este jogador?"
    },
    [PORT_L10N_GUIDE_REVIEW_PREFER] = {
        "Prefer This Player", "このプレイヤーを優先", "Spieler bevorzugen", "Préférer ce joueur",
        "Preferir a este jugador", "Preferir a este jugador", "Preferisci questo giocatore", "이 플레이어 선호", "偏好此玩家", "Preferir este jogador"
    },
    [PORT_L10N_GUIDE_REVIEW_ATTITUDE] = {
        "Avoid: Bad Attitude", "回避: マナー違反", "Meiden: Schlechtes Verhalten", "Éviter : Mauvaise attitude",
        "Evitar: Mala actitud", "Evitar: Mala actitud", "Evita: Cattivo atteggiamento", "피하기: 불량한 태도", "避開：態度不佳", "Evitar: Má conduta"
    },
    [PORT_L10N_GUIDE_REVIEW_NAME] = {
        "Avoid: Offensive Name", "回避: 不適切な名前", "Meiden: Anstößiger Name", "Éviter : Nom offensant",
        "Evitar: Nombre ofensivo", "Evitar: Nombre ofensivo", "Evita: Nome offensivo", "피하기: 부적절한 이름", "避開：不雅名稱", "Evitar: Nome ofensivo"
    },
    [PORT_L10N_GUIDE_REVIEW_CHEATING] = {
        "Avoid: Cheating", "回避: 不正行為", "Meiden: Cheating", "Éviter : Triche",
        "Evitar: Trampas", "Evitar: Trampas", "Evita: Trucchi", "피하기: 부정행위", "避開：作弊行為", "Evitar: Trapaça"
    },
    [PORT_L10N_GUIDE_REVIEW_QUITTING] = {
        "Avoid: Quitting Early", "回避: 途中退出", "Meiden: Vorzeitiges Verlassen", "Éviter : Abandon précoce",
        "Evitar: Abandonar partida", "Evitar: Abandonar partida", "Evita: Abbandono anticipato", "피하기: 중도 이탈", "避開：中途離場", "Evitar: Sair antes"
    },
    [PORT_L10N_GUIDE_SELECT_STORAGE] = {
        "Select Storage Device", "保存機器を選択", "Speichergerät wählen", "Choisir un périphérique",
        "Seleccionar almacenamiento", "Seleccionar almacenamiento", "Scegli periferica", "저장 장치 선택", "選擇儲存裝置", "Selecionar armazenamento"
    },
    [PORT_L10N_GUIDE_SELECT_STORAGE_BODY] = {
        "Choose where to save this game's data.", "このゲームのデータを保存する場所を選んでください。", "Wähle aus, wo Spieldaten gespeichert werden.", "Choisissez où enregistrer les données du jeu.",
        "Elige dónde guardar los datos de este juego.", "Elige dónde guardar los datos de este juego.", "Scegli dove salvare i dati di questo gioco.", "이 게임 데이터를 저장할 위치를 선택하세요.", "請選擇此遊戲資料的儲存位置。", "Escolha onde salvar os dados deste jogo."
    },
    [PORT_L10N_GUIDE_STORAGE_FREE_FMT] = {
        "%1 free", "空き %1", "%1 frei", "%1 libre",
        "%1 libre", "%1 libre", "%1 liberi", "%1 여유", "剩餘 %1", "%1 livre"
    },
    [PORT_L10N_GUIDE_STORAGE_NO_SPACE] = {
        "That device does not have enough free space.", "この機器には十分な空き容量がありません。", "Dieses Gerät hat nicht genug freien Speicherplatz.", "Ce périphérique manque d'espace libre.",
        "Ese dispositivo no tiene suficiente espacio libre.", "Ese dispositivo no tiene suficiente espacio libre.", "Spazio libero insufficiente su questa periferica.", "해당 장치에 여유 공간이 부족합니다.", "此裝置的可用空間不足。", "Esse dispositivo não tem espaço livre suficiente."
    },
    [PORT_L10N_GUIDE_ENTER_TEXT] = {
        "Enter Text", "テキスト入力", "Text eingeben", "Saisir du texte",
        "Introducir texto", "Ingresar texto", "Inserisci testo", "텍스트 입력", "輸入文字", "Digitar texto"
    },
    [PORT_L10N_GUIDE_OSK_PAD_HINT_FMT] = {
        "A: %1   X: Delete   Y: Shift   Start: Done",
        "A: %1   X: 削除   Y: シフト   Start: 完了",
        "A: %1   X: Löschen   Y: Umschalt   Start: Fertig",
        "A : %1   X : Effacer   Y : Maj   Start : Terminé",
        "A: %1   X: Borrar   Y: Mayús   Start: Hecho",
        "A: %1   X: Borrar   Y: Mayús   Start: Listo",
        "A: %1   X: Elimina   Y: Maiusc   Start: Fatto",
        "A: %1   X: 삭제   Y: 시프트   Start: 완료",
        "A：%1   X：刪除   Y：大小寫   Start：完成",
        "A: %1   X: Apagar   Y: Shift   Start: Pronto"
    },
    [PORT_L10N_GUIDE_OSK_OFFLINE_HINT] = {
        "   RB: Offline Only", "   RB: オフラインのみ", "   RB: Nur offline", "   RB : Hors ligne",
        "   RB: Solo sin conexión", "   RB: Solo sin conexión", "   RB: Solo offline", "   RB: 오프라인 전용", "   RB：僅限離線", "   RB: Somente offline"
    },

    // ---- Invite module ----
    [PORT_L10N_INVITE_NO_LOBBY] = {
        "Host or join a System Link or Live lobby first.",
        "先にシステムリンクまたは Live ロビーを作成・参加してください。",
        "Erstelle oder betrete zuerst eine System-Link- oder Live-Lobby.",
        "Créez ou rejoignez d'abord un salon multiconsole ou Live.",
        "Crea o únete primero a una sala de Interconexión o Live.",
        "Crea o únete primero a una sala de Interconexión o Live.",
        "Crea o unisciti prima a una sala System Link o Live.",
        "먼저 시스템 연결 또는 Live 로비를 생성하거나 참가하세요.",
        "請先建立或加入系統連線或 Live 大廳。",
        "Crie ou entre primeiro em uma sala Conexão Xbox ou Live."
    },
    [PORT_L10N_INVITE_CLOSED] = {
        "This lobby is closed to invites.",
        "このロビーは招待を受け付けていません。",
        "Diese Lobby erlaubt keine Einladungen.",
        "Ce salon est fermé aux invitations.",
        "Esta sala está cerrada a invitaciones.",
        "Esta sala está cerrada a invitaciones.",
        "Questa sala è chiusa agli inviti.",
        "이 로비는 초대가 닫혀 있습니다.",
        "此大廳不開放邀請。",
        "Esta sala está fechada para convites."
    },
    [PORT_L10N_INVITE_CODE_EMPTY] = {
        "Type or paste the lobby code a friend shared.",
        "フレンドから共有されたロビーコードを入力または貼り付けてください。",
        "Tippe oder füge den Lobby-Code eines Freundes ein.",
        "Saisissez ou collez le code de salon partagé par un ami.",
        "Escribe o pega el código de sala compartido por un amigo.",
        "Escribe o pega el código de sala compartido por un amigo.",
        "Digita o incolla il codice sala condiviso da un amico.",
        "친구가 공유한 로비 코드를 입력하거나 붙여넣으세요.",
        "請輸入或貼上好友分享的大廳代碼。",
        "Digite ou cole o código da sala compartilhado por um amigo."
    },
    [PORT_L10N_INVITE_CODE_PREFIX] = {
        "A lobby code starts with H3-.",
        "ロビーコードは H3- で始まります。",
        "Ein Lobby-Code beginnt mit H3-.",
        "Un code de salon commence par H3-.",
        "Un código de sala empieza por H3-.",
        "Un código de sala comienza con H3-.",
        "Un codice sala inizia con H3-.",
        "로비 코드는 H3-(으)로 시작합니다.",
        "大廳代碼開頭應為 H3-。",
        "Um código da sala começa com H3-."
    },
    [PORT_L10N_INVITE_CODE_CHAR] = {
        "That is not a lobby code: it has a character no code has.",
        "無効な文字が含まれているため、ロビーコードではありません。",
        "Ungültiger Lobby-Code: enthält ein unzulässiges Zeichen.",
        "Ce n'est pas un code de salon : il contient un caractère invalide.",
        "No es un código de sala: contiene un carácter no válido.",
        "No es un código de sala: contiene un carácter no válido.",
        "Non è un codice sala: contiene un carattere non valido.",
        "올바른 로비 코드가 아닙니다: 잘못된 문자가 포함되어 있습니다.",
        "這不是有效的大廳代碼：包含無效字元。",
        "Não é um código da sala: contém um caractere inválido."
    },
    [PORT_L10N_INVITE_CODE_SHORT] = {
        "That code is too short: part of it is missing.",
        "コードが短すぎます: 一部が欠けています。",
        "Dieser Code ist zu kurz: ein Teil fehlt.",
        "Ce code est trop court : il en manque une partie.",
        "Ese código es demasiado corto: falta una parte.",
        "Ese código es demasiado corto: falta una parte.",
        "Questo codice è troppo corto: manca una parte.",
        "코드가 너무 짧습니다: 일부가 누락되었습니다.",
        "此代碼過短：缺少部分內容。",
        "Esse código é muito curto: falta uma parte."
    },
    [PORT_L10N_INVITE_CODE_LONG] = {
        "That code is too long for a lobby code.",
        "ロビーコードにしては長すぎます。",
        "Dieser Code ist zu lang für einen Lobby-Code.",
        "Ce code est trop long pour un code de salon.",
        "Ese código es demasiado largo para ser un código de sala.",
        "Ese código es demasiado largo para ser un código de sala.",
        "Questo codice è troppo lungo per un codice sala.",
        "로비 코드로 사용하기에 너무 깁니다.",
        "此代碼過長，非有效大廳代碼。",
        "Esse código é muito longo para um código da sala."
    },
    [PORT_L10N_INVITE_CODE_CHECKSUM] = {
        "That code is damaged: check that it was copied whole.",
        "コードが破損しています: 最後まで正しくコピーしたか確認してください。",
        "Dieser Code ist beschädigt: prüfe, ob er vollständig kopiert wurde.",
        "Ce code est endommagé : vérifiez qu'il a été copié en entier.",
        "Ese código está dañado: comprueba que se copió completo.",
        "Ese código está dañado: revisa que se haya copiado completo.",
        "Questo codice è danneggiato: controlla che sia stato copiato intero.",
        "코드가 손상되었습니다: 전체가 복사되었는지 확인하세요.",
        "此代碼有誤：請確認是否已完整複製。",
        "Esse código está danificado: verifique se foi copiado por inteiro."
    },
    [PORT_L10N_INVITE_CODE_VERSION] = {
        "That code was made by a newer version of the game.",
        "このコードはより新しいバージョンのゲームで作成されました。",
        "Dieser Code stammt aus einer neueren Version des Spiels.",
        "Ce code a été créé par une version plus récente du jeu.",
        "Ese código fue creado por una versión más reciente del juego.",
        "Ese código fue creado por una versión más reciente del juego.",
        "Questo codice è stato creato da una versione più recente del gioco.",
        "이 코드는 더 최신 버전의 게임에서 생성되었습니다.",
        "此代碼由較新版本的遊戲產生。",
        "Esse código foi criado por uma versão mais recente do jogo."
    },
    [PORT_L10N_INVITE_CODE_UNKNOWN] = {
        "That code does not name a lobby.",
        "このコードは有効なロビーを指していません。",
        "Dieser Code gehört zu keiner Lobby.",
        "Ce code ne correspond à aucun salon.",
        "Ese código no corresponde a ninguna sala.",
        "Ese código no corresponde a ninguna sala.",
        "Questo codice non corrisponde a nessuna sala.",
        "이 코드는 유효한 로비를 가리키지 않습니다.",
        "此代碼未對應任何大廳。",
        "Esse código não corresponde a nenhuma sala."
    },
    [PORT_L10N_INVITE_CODE_FAIL] = {
        "The lobby code could not be made.",
        "ロビーコードを作成できませんでした。",
        "Der Lobby-Code konnte nicht erstellt werden.",
        "Impossible de créer le code du salon.",
        "No se pudo crear el código de sala.",
        "No se pudo crear el código de sala.",
        "Impossibile creare il codice sala.",
        "로비 코드를 생성할 수 없습니다.",
        "無法產生大廳代碼。",
        "Não foi possível gerar o código da sala."
    },
    [PORT_L10N_INVITE_TOAST_TEXT_FMT] = {
        "%1 invited you to play",
        "%1 からプレイ招待",
        "%1 hat dich eingeladen",
        "%1 vous invite à jouer",
        "%1 te invitó a jugar",
        "%1 te invitó a jugar",
        "%1 ti ha invitato",
        "%1님의 게임 초대",
        "%1 邀請您加入遊戲",
        "%1 convidou você"
    },
    [PORT_L10N_INVITE_TOAST_HINT] = {
        "Open invite", "招待を開く", "Einladung öffnen", "Ouvrir l'invitation",
        "Abrir invitación", "Abrir invitación", "Apri invito", "초대 열기", "開啟邀請", "Abrir convite"
    },
    [PORT_L10N_INVITE_E_SYSTEM_LINK] = {
        "That is a System Link lobby, and System Link is off on this PC.",
        "システムリンクロビーですが、このPCではシステムリンクがオフです。",
        "Das ist eine System-Link-Lobby, aber System Link ist auf diesem PC aus.",
        "C'est un salon multiconsole, mais la Liaison multiconsole est désactivée.",
        "Es una sala de Interconexión, pero Interconexión está desactivada en este PC.",
        "Es una sala de Interconexión, pero Interconexión está desactivada en esta PC.",
        "È una sala System Link, ma System Link è disattivato su questo PC.",
        "시스템 연결 로비이지만 이 PC에서 시스템 연결이 꺼져 있습니다.",
        "這是系統連線大廳，但此電腦已關閉系統連線。",
        "É uma sala Conexão Xbox, mas a Conexão Xbox está desligada neste PC."
    },
    [PORT_L10N_INVITE_E_LIVE] = {
        "That is a Live lobby: sign in to Live to join it.",
        "Live ロビーです: 参加するには Live にサインインしてください。",
        "Das ist eine Live-Lobby: melde dich bei Live an, um beizutreten.",
        "C'est un salon Live : connectez-vous à Live pour le rejoindre.",
        "Es una sala Live: inicia sesión en Live para unirte.",
        "Es una sala Live: inicia sesión en Live para unirte.",
        "È una sala Live: accedi a Live per unirti.",
        "Live 로비입니다: 참가하려면 Live에 로그인하세요.",
        "這是 Live 大廳：請先登入 Live 才能加入。",
        "É uma sala Live: entre no Live para participar."
    },
    [PORT_L10N_INVITE_E_OWN] = {
        "That is your own lobby.",
        "自分のロビーです。",
        "Das ist deine eigene Lobby.",
        "C'est votre propre salon.",
        "Es tu propia sala.",
        "Es tu propia sala.",
        "È la tua stessa sala.",
        "본인의 로비입니다.",
        "這是您自己的大廳。",
        "Essa é a sua própria sala."
    },
    [PORT_L10N_INVITE_E_GENERIC] = {
        "That is not a lobby this game can join.",
        "このゲームでは参加できないロビーです。",
        "Dieser Lobby kann dieses Spiel nicht beitreten.",
        "Ce jeu ne peut pas rejoindre ce salon.",
        "Este juego no puede unirse a esa sala.",
        "Este juego no puede unirse a esa sala.",
        "Questo gioco non può unirsi a quella sala.",
        "이 게임으로 참가할 수 없는 로비입니다.",
        "此遊戲無法加入該大廳。",
        "Este jogo não pode entrar nessa sala."
    },
};

PORT_MS_ABI const char *port_l10n_get(int id)
{
    if (id < 0 || id >= PORT_L10N_STR_COUNT)
        return "";
    const int lang = port_l10n_language();
    const char *s = k_l10n[id][lang >= 0 && lang < PORT_L10N_LANG_COUNT ? lang : PORT_L10N_EN];
    return (s && s[0]) ? s : (k_l10n[id][PORT_L10N_EN] ? k_l10n[id][PORT_L10N_EN] : "");
}

PORT_MS_ABI const char *port_l10n_text(const char *english)
{
    if (!english || !english[0])
        return english ? english : "";
    const int lang = port_l10n_language();
    if (lang == PORT_L10N_EN)
        return english;
    for (int i = 0; i < PORT_L10N_STR_COUNT; ++i) {
        const char *en = k_l10n[i][PORT_L10N_EN];
        if (en && same_text(en, english)) {
            const char *tr = k_l10n[i][lang];
            return (tr && tr[0]) ? tr : english;
        }
    }
    return english;
}

PORT_MS_ABI void port_l10n_fmt4(char *out, unsigned long capacity, int id,
                                const char *arg1, const char *arg2, const char *arg3, const char *arg4)
{
    if (!out || capacity == 0)
        return;
    out[0] = 0;
    const char *fmt = port_l10n_get(id);
    const char *args[4] = { arg1 ? arg1 : "", arg2 ? arg2 : "", arg3 ? arg3 : "", arg4 ? arg4 : "" };
    char chunk[2] = { 0, 0 };
    for (const char *p = fmt; *p != 0; ) {
        if (p[0] == '%' && p[1] >= '1' && p[1] <= '4') {
            append(out, capacity, args[p[1] - '1']);
            p += 2;
        } else {
            const unsigned char c = (unsigned char)*p;
            const unsigned long sz = c < 0x80 ? 1 : c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1;
            char utf[5];
            unsigned long k = 0;
            for (; k < sz && p[k] != 0; ++k)
                utf[k] = p[k];
            utf[k] = 0;
            append(out, capacity, utf);
            p += k;
        }
    }
    (void)chunk;
}

PORT_MS_ABI void port_l10n_fmt(char *out, unsigned long capacity, int id, const char *arg1, const char *arg2)
{
    port_l10n_fmt4(out, capacity, id, arg1, arg2, 0, 0);
}
