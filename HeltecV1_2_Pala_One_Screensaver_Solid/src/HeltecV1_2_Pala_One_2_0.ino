#include <heltec-eink-modules.h>
#include "pala_planet_assets.h"
EInkDisplay_WirelessPaperV1_2 display;



#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

#include <LittleFS.h>
#define FS LittleFS

#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>
U8G2_FOR_ADAFRUIT_GFX u8g2;

#include <esp_timer.h>
#include <esp_wifi.h>
#include <esp_bt.h>
#include <esp_sleep.h>

// ============================================================================
//  Firmware / Product constants
// ============================================================================
#define FW_VERSION "2.0.0"

static const int SCREEN_W = 250;
static const int SCREEN_H = 122;

static const uint8_t MAX_BOOKMARKS = 12;
static const int MAX_BOOKS = 80;
static const int MAX_FOLDERS = 32;
static const int MAX_PAGES = 10000;
static const int MAX_LIBRARY_ENTRIES = (MAX_BOOKS * 2) + (MAX_FOLDERS * 2) + 8;
static const int MAX_CHAPTERS = 128;
static const int OFFSET_CACHE_SIZE = 96;
static const int MAX_LIST_ITEMS = 16;
static const int MAX_LIST_TEXT = 64;

static const int PREFETCH_AHEAD_PAGES = 1;
static const int READER_IDLE_PREFETCH_PAGES = 1;

static const uint32_t DOUBLE_MS = 300;
static const uint32_t LONG_MS = 850;
static const uint32_t DEBOUNCE_MS = 14;

static const uint32_t SAVE_EVERY_MS = 7000;
static const uint32_t TOAST_MS = 650;
static const uint32_t UPLOAD_AUTO_EXIT_MS = 15UL * 60UL * 1000UL;
static const uint32_t BAT_CACHE_MS = 120000;

static const uint32_t STATS_MIN_PAGE_MS = 3000;     // faster = skimming, not counted
static const uint32_t STATS_MAX_PAGE_MS = 300000;   // longer = put aside, capped
static const uint32_t STATS_FLUSH_PAGES = 5;
static const uint32_t STATS_MIN_ESTIMATE_S = 180;
static const int PIG_GOAL = 100;
static const uint32_t PIG_PALA_DELAY_MS = 1800;
static const char* PLANET_FILE = "/planet.bin";
// Shorter texts are articles: a sheet in the list, no building site on the planet.
// The Mac app has the same limit (ARTICLE_BYTES in tools/sync_books.py).
static const uint32_t PLANET_MIN_BOOK_BYTES = 60000;
static const uint32_t PLANET_MIN_READ_BYTES = 2000;    // read this much before the site opens
static const int PLANET_MAX_SITES = 100;
static const int PLANET_WORLD_SITES = 6;        // books per world, then the next one opens
static const int PLANET_MAX_WORLDS = PLANET_MAX_SITES / PLANET_WORLD_SITES + 1;
static const int PLANET_DAY_PAGES = 10;         // daily goal, keeps the series alive
static const uint32_t PLANET_DAY_S = 18 * 3600UL;         // from here on it's the next day
static const uint32_t PLANET_SERIES_S = 48 * 3600UL;      // longer pause: the series starts again
static const int PLANET_FIND_EVERY = 80;        // pages between two finds, plus up to 40 by chance
static const int PLANET_FIND_SERIES = 7;        // every so many days in a row bring a rare find
static const int PLANET_FIND_RARE = 12;         // finds from here on are rare ...
static const int PLANET_FIND_LEGENDARY = 20;    // ... and very rare
static const uint8_t PLANET_OPEN = 255;         // not chosen yet
static const uint32_t PLANET_MAGIC_V1 = 0x31544C50UL;   // like V2, but with a longer title
static const uint32_t PLANET_MAGIC_V2 = 0x32544C50UL;   // one endless planet, no finds
static const int PLANET_MAX_DAMAGE = 3;
static const uint32_t PLANET_DECAY_DAYS[PLANET_MAX_DAMAGE] = {3, 6, 10};   // without reading, per damage level
static const int PLANET_REPAIR_PAGES = 8;       // pages to read per damage level
static const int PLANET_UNITS_PER_SITE = 9;     // 5 building stages, 3 trees, 1 bush
static const int PLANET_TOP = 70;               // highest point of the horizon
static const int PLAN_DAYS = 366;
static const int PLAN_MAX_OWED = 7;             // after a long break, a week of reading repairs everything
static const int PLAN_FIND_EVERY = 7;           // every so many ticked days bring a find
static const uint32_t PLAN_INDEX_MAGIC = 0x31594450UL;   // "PDY1"

static const int FULL_REFRESH_EVERY_N_PAGES = 100;
static const int MENU_FULL_REFRESH_EVERY = 60;

static const int MARGIN_X = 0;
static const int TOP_PAD = 0;
static const int BOT_PAD = 0;
static const int STATUS_H = 8;

static const bool SHOW_PROGRESS_BAR = true;
static const bool SHOW_PAGE_NUMBER = true;
static const bool ENABLE_DEEP_SLEEP = true;

static const uint8_t* PAGE_FONT = u8g2_font_6x10_tf;
const uint8_t* MAIN_FONT = u8g2_font_helvR08_te;
const uint8_t* BOLD_FONT = u8g2_font_helvB08_te;

#define BTN 0
#define HAS_BATTERY 1
#if HAS_BATTERY
  #define BAT_ADC_CTRL 19
  #define BAT_ADC_IN   20
#endif

// ============================================================================
//  Types
// ============================================================================
enum Mode {
  MODE_LIBRARY,
  MODE_READER,
  MODE_UPLOAD,
  MODE_ABOUT,
  MODE_SETTINGS,
  MODE_LIST,
  MODE_BM_BOOK_SELECT,
  MODE_BM_LIST,
  MODE_BM_PREVIEW,
  MODE_CHAPTERS,
  MODE_STATS,
  MODE_PIG,
  MODE_PLANET,
  MODE_BUILD,
  MODE_PLAN
};

enum ReaderLongPressAction {
  LONGPRESS_BOOKMARK = 0
};

enum LibraryEntryType {
  LIB_ENTRY_BACK,
  LIB_ENTRY_FOLDER,
  LIB_ENTRY_BOOKS,
  LIB_ENTRY_BOOK,
  LIB_ENTRY_BOOKMARKS,
  LIB_ENTRY_LIST,
  LIB_ENTRY_APPS,
  LIB_ENTRY_PLANET,
  LIB_ENTRY_PIG,
  LIB_ENTRY_SETTINGS,
  LIB_ENTRY_ABOUT,
  LIB_ENTRY_UPLOAD
};

struct BookInfo {
  char name[80];
  char path[256];   // a cut off path can't be opened or deleted
  size_t size;
  char folder[64];
  bool plan;        // reading plan, always on top
};

struct LayoutMetrics {
  int ascent;
  int descent;
  int lineH;
  int maxWidth;
  int maxLines;
};

struct RuntimeSettings {
  int fontSize = 8;
  uint32_t sleepSecs = 120;
  int lineGap = 0;
  int readerLongPressAction = LONGPRESS_BOOKMARK;
};

struct LibraryState {
  BookInfo books[MAX_BOOKS];
  int bookCount = 0;

  char folders[MAX_FOLDERS][64];
  int folderCount = 0;

  int selectedItem = 0;
  String currentFolder;
  bool booksFolderMode = false;
  bool appsMode = false;

  LibraryEntryType entryTypes[MAX_LIBRARY_ENTRIES];
  int entryRefs[MAX_LIBRARY_ENTRIES];
  int entryDepths[MAX_LIBRARY_ENTRIES];
  int entryCount = 0;

  bool folderExpanded[MAX_FOLDERS] = {false};

  int marqueeOffset = 0;
  uint32_t marqueeLastMs = 0;
  bool marqueeActive = false;
  int marqueeIdx = -1;
};

struct ReaderState {
  File file;
  String currentBookKey;
  String currentBookPath;
  int pageIndex = 0;

  uint32_t pageOffsets[MAX_PAGES];
  int knownPages = 0;
  bool eofReached = false;

  uint32_t lastPageStartOffset = 0;
  int pageTurnsSinceFull = 0;

  uint32_t lastSaveMs = 0;
  int lastSavedPage = -1;

  // Only for a reading plan: the open day ends here, its headings end there
  uint32_t endOffset = 0;
  uint32_t boldUntil = 0;
};

struct BookmarkUiState {
  int bookIndex = 0;
  int selectedIndex = 0;
  uint16_t pages[MAX_BOOKMARKS];
  uint32_t offsets[MAX_BOOKMARKS];
  uint8_t count = 0;

  bool previewActive = false;
  int previewSavedPage = 0;
};

struct ToastState {
  String msg;
  uint32_t untilMs = 0;
};

struct ListItem {
  char text[MAX_LIST_TEXT + 1];
  uint8_t done = 0;
};

struct ListState {
  ListItem items[MAX_LIST_ITEMS];
  int count = 0;
  int selectedIndex = 0;
};

struct SettingsUiState {
  int selectedIndex = 0;
};

// Per-book reading statistics, packed into a single NVS value.
struct BookStats {
  uint32_t bytes = 0;     // text actually read (independent of the font size)
  uint32_t seconds = 0;
  bool finished = false;
};

struct TotalStats {
  uint32_t pages = 0;
  uint32_t seconds = 0;
  uint32_t finished = 0;
};

// Not yet saved reading activity of the open book.
struct StatsState {
  uint32_t pageShownMs = 0;   // 0 = no page is being timed
  uint32_t pageOffset = 0;
  uint32_t pages = 0;
  uint32_t ms = 0;
  uint32_t bytes = 0;
  uint32_t furthest = 0;
  bool finished = false;
  bool moved = false;
};

enum PigPhase : uint8_t { PIG_SETUP, PIG_PLAY, PIG_OVER };
enum PigEvent : uint8_t { PIG_EV_NONE, PIG_EV_BUST, PIG_EV_BANK };

// Saved as a blob so that a game survives deep sleep.
struct PigGame {
  uint8_t phase = PIG_SETUP;
  uint8_t players = 2;
  uint8_t vsPala = 0;       // player 1 (index) is the device
  uint8_t starter = 0;
  uint8_t current = 0;
  uint8_t die = 0;          // 0 = nothing rolled yet
  uint8_t pot = 0;
  uint8_t event = PIG_EV_NONE;
  uint8_t eventPlayer = 0;
  uint8_t eventPoints = 0;
  uint8_t scores[4] = {0, 0, 0, 0};
};

// What a building site consists of. The first four are also indexes into
// PlanetSite::green; every one but the stages is chosen once by the reader.
enum PlanetUnit { UNIT_TREE_LEFT, UNIT_TREE_RIGHT, UNIT_TREE_BETWEEN, UNIT_BUSH, UNIT_STAGE, UNIT_WORLD };

enum WorldStyle : uint8_t { WORLD_GREEN, WORLD_WINTER, WORLD_DESERT, WORLD_SEA, WORLD_MOON, WORLD_NIGHT, WORLD_STYLES };

// One building site per book. Stays when the book is deleted.
struct PlanetSite {
  uint32_t book = 0;                 // hash in the preference key of the book
  uint16_t permille = 0;             // reading progress, never goes back
  uint8_t building = PLANET_OPEN;
  uint8_t shown = 0;                 // units the reader has looked at
  uint8_t green[4] = {PLANET_OPEN, PLANET_OPEN, PLANET_OPEN, PLANET_OPEN};
  char title[40] = "";
  uint8_t damage = 0;                // 0 = fine ... PLANET_MAX_DAMAGE = ruin
  uint8_t repair = 0;                // pages read towards the next repair step; plan: days still missing
  uint8_t repaired = 0;              // a repair step still has to be shown
  uint8_t reserved = 0;
  // Since V3
  uint16_t sizeKb = 0;
  uint8_t finds[4] = {0, 0, 0, 0};   // number + 1
  uint8_t built = 0;                 // units reached so far; a ruin stays at this point
  uint8_t plan = 0;                  // belongs to a reading plan: grows and decays with its days
};
static const size_t PLANET_SITE_V2_SIZE = offsetof(PlanetSite, sizeKb);

struct PlanetHeader {
  uint32_t magic = 0x33544C50UL;     // "PLT3"
  uint16_t count = 0;
  uint16_t last = 0;                 // site of the last read book
};

struct PlanetExtra {
  uint32_t dayStart = 0;             // first reading of the current day; 0 = never
  uint16_t dayPages = 0;
  uint16_t series = 0;               // days in a row with the daily goal reached
  uint16_t findLeft = 25;            // pages until the next find
  uint16_t pageBytes = 0;            // average text per page, for "12 pages to go"
  uint8_t dayDone = 0;
  uint8_t news = 0;                  // number + 1 of the first find that wasn't looked at yet
  uint8_t newsDaily = 0;             // it was the reward for the series
  uint8_t reserved = 0;
  uint8_t finds[41] = {0};                    // how often each was found, with room for more
  uint8_t queue[7] = {0};                     // more finds to look at, like news
  uint8_t worlds[PLANET_MAX_WORLDS] = {0};    // style of each world
};

struct PlanetState {
  PlanetHeader head;
  PlanetExtra extra;
  PlanetSite sites[PLANET_MAX_SITES];
  bool loaded = false;
};

// Choosing what to build and showing what is new, while reading or from the app.
struct BuildState {
  int site = 0;
  int slot = UNIT_STAGE;             // UNIT_STAGE = the building itself
  int option = 0;
  uint8_t offers[3] = {0, 0, 0};
  uint8_t skipped = 0;               // bit per slot: "later"
  bool choosing = false;
  bool inReader = false;
  bool atEnd = false;                // the book was just finished
  bool find = false;                 // showing a find
  bool globe = false;                // showing the whole planet after finishing a book
  bool plan = false;                 // the site of a reading plan ...
  bool toPlan = false;               // ... and afterwards back to its list
  int ticked = 0;                    // day of the year + 1 that was just ticked off
  bool healed = false;
  bool grown = false;
};

// Reading plan: what is saved about it. Days are days of its year, from 0.
struct PlanFile {
  uint32_t magic = 0x314E4C50UL;     // "PLN1"
  uint32_t firstDay = 0;             // January 1, in days since 1970
  uint32_t start = 0;                // opened for the first time; earlier days don't count as missed
  uint32_t seen = 0;                 // up to this day the missed ones are counted
  uint8_t have[46] = {0};            // one bit per day of the plan
  uint8_t done[46] = {0};            // ticked off
  uint8_t owed = 0;                  // ticks until the building is intact again
  uint8_t reserved[3] = {0, 0, 0};
};

enum PlanView : uint8_t { PLAN_DUE, PLAN_MONTHS, PLAN_MONTH, PLAN_END };

// The open reading plan
struct PlanState {
  String bookKey;
  int year = 0;
  int count = 0;
  uint16_t days[PLAN_DAYS];
  uint32_t offsets[PLAN_DAYS];
  PlanFile file;
  int day = 0;                       // the open one, as a position in days[]
  bool reading = false;              // it was left with a text open
  PlanView view = PLAN_DUE;
  int month = 0;
  int rows[32];
  int rowCount = 0;
  int row = 0;
};

struct UploadState {
  File bookTmpFile;
  File sleepTmpFile;

  String bookTmpPath;
  String bookPendingUtf8Tail;
  String bookFinalName;
  bool bookOk = false;
  String bookError;

  String sleepTmpPath;
  bool sleepOk = false;
  String sleepError;

  uint32_t startedMs = 0;
};

enum SerialUploadPhase {
  SERUP_IDLE,
  SERUP_HEADER,
  SERUP_DATA,
  SERUP_RESYNC
};

struct SerialUploadState {
  SerialUploadPhase phase = SERUP_IDLE;
  String lineBuf;
  String pendingUtf8Tail;
  File tmpFile;
  String tmpPath;
  String finalName;
  uint64_t totalBytes = 0;
  uint64_t receivedBytes = 0;
  uint32_t lastByteMs = 0;
  bool fast = false;          // USB runs at SERUP_FAST_BAUD, books arrive in large blocks
  uint32_t fastMs = 0;        // last sign of life at that speed
  size_t waiting = 0;         // bytes of the next block that are already here
  bool inBlock = false;       // the block is complete and being written
  bool checkDone = false;
  bool screenShown = false;
  uint32_t uploadDoneMs = 0;
  String pendingName;
  String pendingDelPath;
  String pendingDelLeaf;
};

struct BatteryState {
  float rawV = 0.0f;
  float filteredV = 0.0f;
  int pctRaw = 0;
  int pctShown = 0;
  bool valid = false;
  bool low = false;
  uint32_t lastMs = 0;
  float calibrationFactor = 1.00f;
};

struct ButtonState {
  bool stablePressed = false;
  uint32_t lastStableChange = 0;
  uint32_t pressStart = 0;
  bool pressArmed = false;
  uint32_t lastRelease = 0;
  uint8_t clickCount = 0;

  bool shortClick = false;
  bool doubleClick = false;
  bool tripleClick = false;
  bool quadClick = false;
  bool longClick = false;

  void resetClicks() {
    shortClick = false;
    doubleClick = false;
    tripleClick = false;
    quadClick = false;
    longClick = false;
  }

  void resetState() {
    stablePressed = false;
    lastStableChange = 0;
    pressStart = 0;
    pressArmed = false;
    lastRelease = 0;
    clickCount = 0;
    resetClicks();
  }

  bool anyClick() const {
    return shortClick || doubleClick || tripleClick || quadClick || longClick;
  }

  void poll();
};

struct OffsetCacheEntry {
  uint32_t pathHash = 0;
  int page = -1;
  uint32_t offset = 0;
  uint32_t stamp = 0;
};

struct ChapterEntry {
  uint32_t offset;
  char label[32];
};

struct ChapterState {
  ChapterEntry entries[MAX_CHAPTERS];
  int count = 0;
  int selectedIndex = 0;
};

// ============================================================================
//  Globals
// ============================================================================
Mode mode = MODE_LIBRARY;
WebServer server(80);
Preferences prefs;

RuntimeSettings g_settings;
LibraryState g_library;
ReaderState g_reader;
BookmarkUiState g_bookmarkUi;
ChapterState g_chapters;
ToastState g_toast;
ListState g_list;
SettingsUiState g_settingsUi;
StatsState g_stats;
PigGame g_pig;
int g_pigOption = 1;          // 0 = against the device, 1..3 = 2..4 players
uint32_t g_pigNextMs = 0;
PlanetState g_planet;
BuildState g_build;
int g_planetSite = 0;
int g_planetPage = 0;        // globes of all worlds, then the finds
bool g_planetZoom = false;   // looking at the building sites
String g_planetNote;         // what's new, for one page in the status bar of the reader
RTC_DATA_ATTR uint32_t g_noteBuild = 0;   // last building news and number of finds noted there
RTC_DATA_ATTR uint32_t g_noteFinds = 0;
PlanState g_plan;
RTC_DATA_ATTR int64_t g_clockOffset = 0;  // from time() to the local date and time; 0 = not known
uint8_t g_planetInk = 1;     // 0 = drawing on a night sky
String g_planetNews;
UploadState g_upload;
SerialUploadState g_serUp;
BatteryState g_battery;
ButtonState btns;
OffsetCacheEntry g_offsetCache[OFFSET_CACHE_SIZE];
uint32_t g_offsetCacheStamp = 1;

uint32_t lastUserActionMs = 0;
int menuDrawsSinceFull = 0;
LayoutMetrics g_metrics;
bool g_metricsValid = false;

static char AP_SSID[24] = "PALA-";
static const char* AP_PASS = "palaread";

static const uint8_t BTN_Q = 64;
static const uint32_t BTN_QUEUE_RECOVER_THRESHOLD = 10;
volatile uint8_t btnQHead = 0;
volatile uint8_t btnQTail = 0;
volatile bool btnQState[BTN_Q];
volatile uint32_t btnQTimeMs[BTN_Q];
volatile uint32_t g_isrDropCount = 0;

// ============================================================================
//  Display adapter
// ============================================================================
class HeltecGFXAdapter : public Adafruit_GFX {
public:
  explicit HeltecGFXAdapter(EInkDisplay_WirelessPaperV1_2& d)
    : Adafruit_GFX(SCREEN_W, SCREEN_H), disp(d) {}

  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    uint16_t c = color ? BLACK : WHITE;
    int16_t xx = (SCREEN_W - 1) - x;
    int16_t yy = (SCREEN_H - 1) - y;
    disp.drawPixel(xx, yy, c);
  }

private:
  EInkDisplay_WirelessPaperV1_2& disp;
};
HeltecGFXAdapter gfx(display);

// ============================================================================
//  Forward declarations
// ============================================================================
static void invalidateMetrics();
static const LayoutMetrics& getMetrics();
static void applyFontSize(int sz);
static void loadSettings();
static void markUserActivity();
static void clearButtonQueue();
static void resetInputFrontend();

static bool fsBegin();
static void ensureBooksDir();
static void safeCloseCurrentBook();
static void clearCurrentBookState();
static bool reopenCurrentBookIfNeeded();
static void resetPreviewState();
static void resetUiEphemeralState();
static void resetNavigationState();
static void syncWakeState(bool reading);
static void enterLibraryRoot(bool redraw = true);

static uint32_t hashPath32(const String& path);
static void resetOffsetCache();
static bool lookupOffsetCache(const String& path, int targetPage, int& cachedPage, uint32_t& cachedOffset);
static void storeOffsetCache(const String& path, int page, uint32_t offset);
static void idlePrefetchReader();
static String pageCachePathForBook(const String& path);
static bool loadPageOffsetCacheForBook(const String& path, size_t expectedSize);
static bool onlyWhitespaceFrom(File& f, uint32_t off);
static void savePageOffsetCacheForBook(const String& path, size_t fileSize);
static size_t fsTotalBytesSafe();
static size_t fsUsedBytesSafe();
static size_t fsFreeBytesSafe();

static String prefKeyForBook(const String& path);
static uint32_t pageOffsetForPage(File& f, const String& path, int page);
static inline bool isBookmarkLabelWordChar(char c);
static String readBookmarkLabelAtOffset(File& f, uint32_t off, int page);
static String bmKeyFor(const String& bookKey);
static void deleteBookMetadata(const String& path);
static void migrateBookMetadata(const String& oldPath, const String& newPath);

static void loadBooks();
static bool openBookByIndex(int idx);
static void buildLibraryEntries();

static void drawLibrary();
static void drawAbout();
static void drawListScreen();
static void drawSettings();
static void enterAppsList(LibraryEntryType app);
static void statsPageShown(uint32_t offset);
static void statsPageRead(uint32_t endOffset);
static void statsFlush();
static void drawStats();
static void updatePlanet();
static void renamePlanetSite(const String& oldKey, const String& newKey, const String& title);
static bool planetInterrupt(bool atEnd);
static bool planetPending();
static bool planetUnfinished(const String& bookKey);
static void setPlanetTitle(PlanetSite& site, const String& title);
static void planetBookDeleted(const String& bookKey);
static bool planetLockScreenOn();
static bool planetCanExclude();
extern String g_planetNote;
static bool planetCounts(const String& bookKey, uint32_t size);
static void finishBookDialog();
static int planYear(const String& path);
static bool planActive();
static bool openPlan();
static bool planDone(int i);
static String planShortDate(int i);
static String planFilePath(const String& bookKey);
static int planPermilleForBook(const String& path);
static bool planOpenToday(const String& path);
static bool decayPlanSites();
static uint32_t planSecondsToDecay(const PlanetSite& site);
static String planOwedText(const PlanetSite& site);
static void setPlanClock(int64_t localSeconds);
static uint32_t planToday();
static void drawPlanBox(int x, int y, int size, bool done);
static void drawPlanSite();
static void planShowList(PlanView view);
static void planShowEnd();
static void planShowSite(bool fromReader, int ticked = 0, bool healed = false, bool grown = false);
static void planBack();
static void handleModePlan();
static void drawBuild();
static void handleModeBuild();
static void buildLater();
static void drawPlanet();
static void handleModeStats();
static void enterPig();
static void savePig();
static void handleModePig();
static void enterPlanet();
static void drawPlanetLockScreen();
static void buildNext();
static void handleModePlanet();
static void handleModeSettings();
static void drawBookmarksBookSelect();
static void drawBookmarksList();
static void renderCurrentPage();
static int drawSectionHeader(const char* title, bool bold);
static int drawLegend(const char* text, int x, int baseline, bool draw = true);
static int menuRows(int y, int& lineH, int wanted);
static int planetUnits(const PlanetSite& site);
static bool planetSiteNews(int i);
static void clearPlanetFinds();
static void drawMenuBulletRow(int yBaseline, const String& label, bool selected, bool boldText, int depth, bool systemItem, int scrollOffset = 0, int leadIn = 0);
static void drawChapters();
static void handleModeChapters();
static void jumpToChapter(int idx);
static String chapterCachePathForBook(const String& path);
static void clearChapters();
static bool loadChaptersForBook(const String& path, size_t expectedSize);
static void buildChaptersForBook();
static void drawSleepScreen();
static void deleteBookFile(const String& path);
static void enterBooksList(const String& selectPath);
static void goToSleep();
static void enterDeepSleep();
static uint32_t planetSecondsToDecay();
static void pollSerialUpload();
static bool serialUploadActive();

static void registerWebRoutes();
static void startUploadMode();
static void stopUploadModeToLibrary();

static void handleRoot();
static void handleFiles();
static void handleDelete();
static void handleCreateFolder();
static void handleDeleteFolder();
static void handleMoveBook();
static void handleJumpPageWeb();
static void handleListWeb();
static void handleListSaveWeb();
static void handleListClearDoneWeb();
static void handleBookmarksWeb();
static void handleDeleteBookmarkWeb();
static void handleViewBookmarkWeb();
static void handleExportBookmarksWeb();
static void handleResetConfirm();
static void handleResetDo();
static void handleSettings();
static void handleSettingsPost();
static void handleDeleteSleepImg();
static void handleUploadDone();
static void handleUploadSleepDone();
static void handleUploadBookStream();
static void handleUploadSleepStream();
static void loadListItems();
static void saveListItems();
static bool listHasVisibleItems();
static void sanitizeListText(String& s);

// ============================================================================
//  Basic helpers
// ============================================================================
static bool fsBegin() {
  return FS.begin(true);
}

static size_t fsTotalBytesSafe() {
  return FS.totalBytes();
}

static size_t fsUsedBytesSafe() {
  return FS.usedBytes();
}

static size_t fsFreeBytesSafe() {
  size_t total = fsTotalBytesSafe();
  size_t used = fsUsedBytesSafe();
  return (total >= used) ? (total - used) : 0;
}

static void invalidateMetrics() {
  g_metricsValid = false;
}

static const LayoutMetrics& getMetrics() {
  if (!g_metricsValid) {
    u8g2.setFont(MAIN_FONT);
    g_metrics.ascent = u8g2.getFontAscent();
    g_metrics.descent = u8g2.getFontDescent();
    g_metrics.lineH = (g_metrics.ascent - g_metrics.descent) + g_settings.lineGap;

    int w = SCREEN_W - (MARGIN_X * 2);
    if (w < 50) w = 50;
    g_metrics.maxWidth = w;

    int maxHeight = SCREEN_H - TOP_PAD - BOT_PAD;
    if (SHOW_PROGRESS_BAR || SHOW_PAGE_NUMBER) maxHeight -= STATUS_H;

    g_metrics.maxLines = maxHeight / g_metrics.lineH;
    if (g_metrics.maxLines < 1) g_metrics.maxLines = 1;
    g_metricsValid = true;
  }
  return g_metrics;
}

static void applyFontSize(int sz) {
  switch (sz) {
    case 8:  MAIN_FONT = u8g2_font_helvR08_te; BOLD_FONT = u8g2_font_helvB08_te; break;
    case 10: MAIN_FONT = u8g2_font_helvR10_te; BOLD_FONT = u8g2_font_helvB10_te; break;
    case 12: MAIN_FONT = u8g2_font_helvR12_te; BOLD_FONT = u8g2_font_helvB12_te; break;
    case 14: MAIN_FONT = u8g2_font_helvR14_te; BOLD_FONT = u8g2_font_helvB14_te; break;
    default: MAIN_FONT = u8g2_font_helvR10_te; BOLD_FONT = u8g2_font_helvB10_te; sz = 10; break;
  }
  g_settings.fontSize = sz;
  invalidateMetrics();
}

static void loadSettings() {
  applyFontSize(prefs.getInt("cfg_font", 8));

  g_settings.sleepSecs = (uint32_t)prefs.getInt("cfg_sleep", 120);
  if (g_settings.sleepSecs < 10) g_settings.sleepSecs = 10;
  if (g_settings.sleepSecs > 3600) g_settings.sleepSecs = 3600;

  g_settings.lineGap = prefs.getInt("cfg_lgap", 0);
  if (g_settings.lineGap < 0) g_settings.lineGap = 0;
  if (g_settings.lineGap > 4) g_settings.lineGap = 4;

  g_settings.readerLongPressAction = LONGPRESS_BOOKMARK;
  invalidateMetrics();
}

static inline uint32_t sleepAfterMs() {
  return g_settings.sleepSecs * 1000UL;
}

// ============================================================================
//  Variable CPU clock: 240 MHz on activity, 80 MHz when idle.
//  e-ink / SPI / UART run on the fixed APB clock, so peripherals are
//  unaffected by the CPU frequency.
// ============================================================================
static uint32_t g_lastCpuBoostMs = 0;

static void cpuBoost() {
  g_lastCpuBoostMs = millis();
  if (getCpuFrequencyMhz() != 240UL) setCpuFrequencyMhz(240);
}

static void cpuThrottle() {
  if (getCpuFrequencyMhz() != 80UL &&
      (uint32_t)(millis() - g_lastCpuBoostMs) >= 5000UL) {
    setCpuFrequencyMhz(80);
  }
}

static void markUserActivity() {
  lastUserActionMs = millis();
  cpuBoost();
}

static inline uint32_t isrNowMs() {
  return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

static void clearButtonQueue() {
  noInterrupts();
  btnQHead = 0;
  btnQTail = 0;
  interrupts();
}

// Where in the book pages were saved as quotes, for the sign on these pages.
// The quotes themselves leave the Pala with the next sync. Positions in the text
// and not page numbers: those change with the size of the font.
static String quoteMarksPathForBook(const String& path) {
  return String("/qm_") + prefKeyForBook(path) + ".bin";
}

static bool pageHasQuote(uint32_t start, uint32_t end) {
  const String path = quoteMarksPathForBook(g_reader.currentBookPath);
  if (!FS.exists(path)) return false;
  File f = FS.open(path, "r");
  if (!f) return false;
  bool found = false;
  uint32_t mark = 0;
  while (!found && f.read((uint8_t*)&mark, sizeof(mark)) == (int)sizeof(mark)) found = mark >= start && mark < end;
  f.close();
  return found;
}

static bool addQuoteMark(uint32_t start) {
  if (pageHasQuote(start, start + 1)) return true;
  File f = FS.open(quoteMarksPathForBook(g_reader.currentBookPath), "a");
  if (!f) return false;
  const bool ok = f.write((const uint8_t*)&start, sizeof(start)) == sizeof(start);
  f.close();
  return ok;
}

static void appendPageToQuotesLog() {
  if (g_reader.currentBookPath.length() == 0 || !g_reader.file) return;

  // Versteckte Log-Datei im Root-Verzeichnis öffnen (taucht im Pala-Menü nicht auf)
  File logFile = FS.open("/.zitate_log.txt", "a");
  if (!logFile) {
    showToast("Zitat nicht gespeichert");
    return;
  }

  String bookName = lastPathComponent(g_reader.currentBookPath);
  // Pages of a reading plan start anew every day, but the notes need different numbers
  int currentPage = g_reader.pageIndex + 1 + (planActive() ? g_plan.days[g_plan.day] * 100 + 100 : 0);

  uint32_t startOff = g_reader.lastPageStartOffset;
  String pageContent = "";
  g_reader.file.seek(startOff);
  (void)readPageFromFile(g_reader.file, startOff, false, &pageContent);

  // Markiertes Zitat mit Trenner abspeichern
  logFile.println("---BOOK_START---");
  logFile.print("BOOK:");
  logFile.println(bookName);
  logFile.print("PAGE:");
  logFile.println(currentPage);
  logFile.println("CONTENT:");
  logFile.println(pageContent.c_str());
  const bool saved = logFile.println("---BOOK_END---") > 0;
  logFile.close();

  // Normally the sign in the status bar says it
  if (!saved) showToast("Zitat nicht gespeichert");
  else if (!addQuoteMark(startOff)) showToast("Zitat gespeichert!");
}

void IRAM_ATTR btnISR() {
  uint8_t next = (uint8_t)((btnQHead + 1) % BTN_Q);
  if (next == btnQTail) {
    btnQTail = (uint8_t)((btnQTail + 1) % BTN_Q);
    g_isrDropCount++;
  }
  btnQState[btnQHead] = (digitalRead(BTN) == LOW);
  btnQTimeMs[btnQHead] = isrNowMs();
  btnQHead = next;
}

void ButtonState::poll() {
  resetClicks();

  uint8_t headSnap;
  noInterrupts();
  headSnap = btnQHead;
  interrupts();

  while (btnQTail != headSnap) {
    noInterrupts();
    bool rawPressed = btnQState[btnQTail];
    uint32_t edgeT = btnQTimeMs[btnQTail];
    btnQTail = (uint8_t)((btnQTail + 1) % BTN_Q);
    interrupts();

    if ((uint32_t)(edgeT - lastStableChange) <= DEBOUNCE_MS) continue;
    if (rawPressed == stablePressed) continue;

    bool prevPressed = stablePressed;
    stablePressed = rawPressed;
    lastStableChange = edgeT;

    if (!prevPressed && stablePressed) {
      pressStart = edgeT;
      pressArmed = true;
    }

    if (prevPressed && !stablePressed) {
      if (pressArmed) {
        uint32_t dur = (uint32_t)(edgeT - pressStart);
        if (dur >= LONG_MS) {
          clickCount = 0;
          longClick = true;
        } else {
          clickCount++;
          lastRelease = edgeT;
          if (clickCount >= 4) {
            clickCount = 0;
            quadClick = true;
          }
        }
      }
      pressArmed = false;
      pressStart = 0;
    }
  }

  if (clickCount > 0) {
    uint32_t now = millis();
    // Every further click has the same time, so that four are easy, too
    const bool emit = (uint32_t)(now - lastRelease) > DOUBLE_MS;

    if (emit) {
      if (clickCount == 1) shortClick = true;
      else if (clickCount == 2) doubleClick = true;
      else if (clickCount == 3) tripleClick = true;
      clickCount = 0;
    }
  }
}

static void resetInputFrontend() {
  while (digitalRead(BTN) == LOW) delay(5);
  delay(DEBOUNCE_MS + 8);
  clearButtonQueue();
  btns.resetState();
  markUserActivity();
}

// ============================================================================
//  Book / FS helpers
// ============================================================================
static void safeCloseCurrentBook() {
  statsFlush();
  if (g_reader.file) g_reader.file.close();
}

static void clearCurrentBookState() {
  safeCloseCurrentBook();
  g_reader.currentBookKey = "";
  g_reader.currentBookPath = "";
  g_reader.pageIndex = 0;
  g_reader.knownPages = 0;
  g_reader.eofReached = false;
  g_reader.lastPageStartOffset = 0;
  g_reader.pageTurnsSinceFull = 0;
  g_reader.lastSaveMs = 0;
  g_reader.lastSavedPage = -1;
  g_reader.endOffset = 0;
  g_reader.boldUntil = 0;
}

static void resetPreviewState() {
  g_bookmarkUi.previewActive = false;
  g_bookmarkUi.previewSavedPage = 0;
}

static void resetUiEphemeralState() {
  g_toast.msg = "";
  g_toast.untilMs = 0;
  resetPreviewState();
}

static void resetNavigationState() {
  g_library.currentFolder = "";
  g_library.booksFolderMode = false;
  g_library.appsMode = false;
  g_library.selectedItem = 0;
  g_bookmarkUi.bookIndex = 0;
  g_bookmarkUi.selectedIndex = 0;
}

static bool reopenCurrentBookIfNeeded() {
  if (g_reader.currentBookPath.length() == 0) return false;
  safeCloseCurrentBook();
  g_reader.file = FS.open(g_reader.currentBookPath, "r");
  return (bool)g_reader.file;
}

static void syncWakeState(bool reading) {
  prefs.putInt("wake_mode", reading ? 1 : 0);
  if (reading && g_reader.currentBookPath.length() > 0) prefs.putString("wake_path", g_reader.currentBookPath);
  else prefs.remove("wake_path");
}

static void enterLibraryRoot(bool redraw) {
  safeCloseCurrentBook();
  resetPreviewState();
  resetNavigationState();
  syncWakeState(false);
  mode = MODE_LIBRARY;
  if (redraw) drawLibrary();
}

static void ensureBooksDir() {
  if (!FS.exists("/books")) FS.mkdir("/books");
}

static String stripTxtExt(const String& s) {
  return s.endsWith(".txt") ? s.substring(0, s.length() - 4) : s;
}

static String lastPathComponent(const String& path) {
  int slash = path.lastIndexOf('/');
  return (slash >= 0) ? path.substring(slash + 1) : path;
}

static String folderParent(const String& relPath) {
  int slash = relPath.lastIndexOf('/');
  return (slash < 0) ? String("") : relPath.substring(0, slash);
}

// File names as titles: "_" and "-" inside a name stand for spaces. A dash that
// already has spaces around it separates title and subtitle and stays.
static String prettyTitle(const String& name) {
  String out;
  out.reserve(name.length());
  for (int i = 0; i < (int)name.length(); i++) {
    const bool joins = i > 0 && i + 1 < (int)name.length() && name[i - 1] != ' ' && name[i + 1] != ' ';
    out += name[i] == '_' || (name[i] == '-' && joins) ? ' ' : name[i];
  }
  return out;
}

static String prettyRelativeLabel(const String& relPath) {
  String out;
  out.reserve(relPath.length() + 8);
  for (size_t i = 0; i < relPath.length(); i++) {
    char c = relPath[i];
    if (c == '/') out += " / ";
    else out += c;
  }
  return prettyTitle(stripTxtExt(out));
}

static String folderLeafLabel(const String& relPath) {
  String leaf = lastPathComponent(relPath);
  return prettyTitle(leaf);
}

static bool isFolderExpanded(int idx) {
  if (idx < 0 || idx >= g_library.folderCount) return false;
  return g_library.folderExpanded[idx];
}

static void setFolderExpanded(int idx, bool expanded) {
  if (idx < 0 || idx >= g_library.folderCount) return;
  g_library.folderExpanded[idx] = expanded;
}

static int folderDepth(const String& relPath) {
  if (relPath.length() == 0) return 0;
  int depth = 0;
  for (size_t i = 0; i < relPath.length(); i++) {
    if (relPath[i] == '/') depth++;
  }
  return depth;
}

static bool areFolderAncestorsExpanded(const String& relPath) {
  String parent = folderParent(relPath);
  while (parent.length() > 0) {
    bool found = false;
    for (int i = 0; i < g_library.folderCount; i++) {
      if (String(g_library.folders[i]) == parent) {
        if (!g_library.folderExpanded[i]) return false;
        found = true;
        break;
      }
    }
    if (!found) return false;
    parent = folderParent(parent);
  }
  return true;
}

static String bookLeafLabel(int idx) {
  String leaf = stripTxtExt(lastPathComponent(String(g_library.books[idx].path)));
  return prettyTitle(leaf);
}

static bool isAllowedFolderByte(uint8_t c) {
  return ((c >= 'a' && c <= 'z') ||
          (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') ||
          c == '_' || c == '-' || c == ' ' ||
          c >= 128);
}

static String sanitizeFolderSegment(const String& segment) {
  String clean;
  clean.reserve(segment.length());
  for (size_t i = 0; i < segment.length(); i++) {
    uint8_t c = (uint8_t)segment[i];
    clean += isAllowedFolderByte(c) ? (char)c : '_';
  }
  clean.trim();
  return clean;
}

static String sanitizeFolderInput(const String& raw) {
  String normalized = raw;
  normalized.replace('\\', '/');

  String out;
  int start = 0;
  while (start <= normalized.length()) {
    int slash = normalized.indexOf('/', start);
    String part = (slash >= 0) ? normalized.substring(start, slash) : normalized.substring(start);
    start = (slash >= 0) ? slash + 1 : normalized.length() + 1;

    part.trim();
    if (part.length() == 0 || part == "." || part == "..") continue;
    String clean = sanitizeFolderSegment(part);
    if (clean.length() == 0) continue;
    if (out.length() > 0) out += '/';
    out += clean;
  }
  return out;
}

static String sanitizeUploadedFilename(String fname) {
  int slash = fname.lastIndexOf('/');
  if (slash >= 0) fname = fname.substring(slash + 1);

  String clean;
  clean.reserve(fname.length());
  for (size_t i = 0; i < fname.length(); i++) {
    uint8_t c = (uint8_t)fname[i];
    if ((c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_' || c == '-' || c == ' ' || c == '.' ||
        c >= 128) {
      clean += (char)c;
    } else {
      clean += '_';
    }
  }

  clean.replace("..", "");
  while (clean.startsWith(".")) clean.remove(0, 1);
  if (!clean.endsWith(".txt")) clean += ".txt";
  if (clean.length() == 0) clean = "book.txt";
  return clean;
}

static bool ensureDirRecursive(const String& path) {
  if (path.length() == 0 || path == "/") return true;
  if (FS.exists(path)) return true;

  int slash = path.lastIndexOf('/');
  if (slash > 0) {
    String parent = path.substring(0, slash);
    if (parent.length() > 0 && !FS.exists(parent)) {
      if (!ensureDirRecursive(parent)) return false;
    }
  }
  return FS.mkdir(path);
}

static bool isDirEmpty(const String& path) {
  File dir = FS.open(path);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return false;
  }
  File f = dir.openNextFile();
  bool empty = !f;
  if (f) f.close();
  dir.close();
  return empty;
}

static uint32_t fnv1a32(const char* s) {
  uint32_t h = 2166136261u;
  while (*s) {
    h ^= (uint8_t)(*s++);
    h *= 16777619u;
  }
  return h;
}

static uint32_t hashPath32(const String& path) {
  return fnv1a32(path.c_str());
}

static void resetOffsetCache() {
  for (int i = 0; i < OFFSET_CACHE_SIZE; i++) {
    g_offsetCache[i].pathHash = 0;
    g_offsetCache[i].page = -1;
    g_offsetCache[i].offset = 0;
    g_offsetCache[i].stamp = 0;
  }
  g_offsetCacheStamp = 1;
}

static bool lookupOffsetCache(const String& path, int targetPage, int& cachedPage, uint32_t& cachedOffset) {
  uint32_t h = hashPath32(path);
  bool found = false;
  int bestPage = -1;
  uint32_t bestOffset = 0;
  uint32_t bestStamp = 0;

  for (int i = 0; i < OFFSET_CACHE_SIZE; i++) {
    if (g_offsetCache[i].pathHash != h) continue;
    if (g_offsetCache[i].page > targetPage) continue;
    if (g_offsetCache[i].page > bestPage || (g_offsetCache[i].page == bestPage && g_offsetCache[i].stamp > bestStamp)) {
      bestPage = g_offsetCache[i].page;
      bestOffset = g_offsetCache[i].offset;
      bestStamp = g_offsetCache[i].stamp;
      found = true;
    }
  }

  if (found) {
    cachedPage = bestPage;
    cachedOffset = bestOffset;
  }
  return found;
}

static void storeOffsetCache(const String& path, int page, uint32_t offset) {
  if (page < 0) return;

  uint32_t h = hashPath32(path);
  int slot = -1;
  uint32_t oldestStamp = 0xFFFFFFFFu;

  for (int i = 0; i < OFFSET_CACHE_SIZE; i++) {
    if (g_offsetCache[i].pathHash == h && g_offsetCache[i].page == page) {
      slot = i;
      break;
    }
    if (g_offsetCache[i].page < 0) {
      slot = i;
      break;
    }
    if (g_offsetCache[i].stamp < oldestStamp) {
      oldestStamp = g_offsetCache[i].stamp;
      slot = i;
    }
  }

  if (slot < 0) return;
  g_offsetCache[slot].pathHash = h;
  g_offsetCache[slot].page = page;
  g_offsetCache[slot].offset = offset;
  g_offsetCache[slot].stamp = g_offsetCacheStamp++;
  if (g_offsetCacheStamp == 0) g_offsetCacheStamp = 1;
}

static String prefKeyForBook(const String& path) {
  uint32_t h = fnv1a32(path.c_str());
  char buf[16];
  snprintf(buf, sizeof(buf), "b_%08lx", (unsigned long)h);
  return String(buf);
}



static int savedPageForBookPath(const String& path) {
  String key = prefKeyForBook(path);
  int p = prefs.getInt((key + "_p").c_str(), 0);
  return (p < 0) ? 0 : p;
}

// Reading position of a book in 1/1000, -1 if it isn't known.
static int savedPermilleForBook(const String& path) {
  if (planYear(path) != 0 && FS.exists(planFilePath(prefKeyForBook(path)))) return planPermilleForBook(path);
  const int page = savedPageForBookPath(path);
  if (page == 0) return 0;
  File f = FS.open("/pc_" + prefKeyForBook(path) + ".bin", "r");
  if (!f) return -1;
  // Header of savePageOffsetCacheForBook, followed by the offset of every page
  uint32_t head[3] = {0, 0, 0}, offset = 0;
  uint16_t count = 0;
  bool ok = f.read((uint8_t*)head, sizeof(head)) == sizeof(head) && f.read((uint8_t*)&count, sizeof(count)) == sizeof(count) &&
            count > 0 && head[1] > 0 && f.seek(sizeof(head) + sizeof(count) + min(page, count - 1) * sizeof(offset)) &&
            f.read((uint8_t*)&offset, sizeof(offset)) == sizeof(offset);
  f.close();
  return ok ? (int)min((uint64_t)1000, (uint64_t)offset * 1000 / head[1]) : -1;
}

static uint32_t pageCacheFingerprint() {
  const LayoutMetrics& m = getMetrics();
  uint32_t h = fnv1a32("pala_offsets");
  h = (h * 16777619UL) ^ (uint32_t)m.maxWidth;
  h = (h * 16777619UL) ^ (uint32_t)m.lineH;
  h = (h * 16777619UL) ^ (uint32_t)m.maxLines;
  return h;
}

static String pageCachePathForBook(const String& path) {
  return String("/pc_") + prefKeyForBook(path) + ".bin";
}

static bool loadPageOffsetCacheForBook(const String& path, size_t expectedSize) {
  String cachePath = pageCachePathForBook(path);
  File f = FS.open(cachePath, "r");
  if (!f) return false;

  uint32_t magic = 0;
  uint32_t fileSize = 0;
  uint32_t fingerprint = 0;
  uint16_t count = 0;

  if (f.read((uint8_t*)&magic, sizeof(magic)) != sizeof(magic)) { f.close(); return false; }
  if (f.read((uint8_t*)&fileSize, sizeof(fileSize)) != sizeof(fileSize)) { f.close(); return false; }
  if (f.read((uint8_t*)&fingerprint, sizeof(fingerprint)) != sizeof(fingerprint)) { f.close(); return false; }
  if (f.read((uint8_t*)&count, sizeof(count)) != sizeof(count)) { f.close(); return false; }

  if (magic != 0x50434F47UL || fileSize != (uint32_t)expectedSize || fingerprint != pageCacheFingerprint() || count == 0 || count > MAX_PAGES) {
    f.close();
    return false;
  }

  g_reader.knownPages = 0;
  for (uint16_t i = 0; i < count; i++) {
    uint32_t off = 0;
    if (f.read((uint8_t*)&off, sizeof(off)) != sizeof(off)) break;
    g_reader.pageOffsets[i] = off;
    g_reader.knownPages++;
  }
  f.close();

  if (g_reader.knownPages == 0) {
    g_reader.knownPages = 1;
    g_reader.pageOffsets[0] = 0;
    return false;
  }

  // Drop trailing pages that start at/after the end of the text.
  if (g_reader.file) {
    while (g_reader.knownPages > 1 &&
           onlyWhitespaceFrom(g_reader.file, g_reader.pageOffsets[g_reader.knownPages - 1])) {
      g_reader.knownPages--;
      g_reader.eofReached = true;
    }
  }
  return true;
}

static void savePageOffsetCacheForBook(const String& path, size_t fileSize) {
  if (g_reader.knownPages <= 1 || planActive()) return;   // a plan only knows the pages of one day

  String cachePath = pageCachePathForBook(path);
  File f = FS.open(cachePath, "w");
  if (!f) return;

  uint32_t magic = 0x50434F47UL;
  uint32_t size32 = (uint32_t)fileSize;
  uint32_t fp32 = pageCacheFingerprint();
  uint16_t count16 = (uint16_t)min(g_reader.knownPages, MAX_PAGES);

  f.write((const uint8_t*)&magic, sizeof(magic));
  f.write((const uint8_t*)&size32, sizeof(size32));
  f.write((const uint8_t*)&fp32, sizeof(fp32));
  f.write((const uint8_t*)&count16, sizeof(count16));
  f.write((const uint8_t*)g_reader.pageOffsets, count16 * sizeof(uint32_t));
  f.close();
}

static void sanitizeListText(String& s) {
  s.replace("\r", "");
  s.replace("\n", " ");
  s.replace("\t", " ");
  while (s.indexOf("  ") != -1) s.replace("  ", " ");
  s.trim();
  if ((int)s.length() > MAX_LIST_TEXT) s = s.substring(0, MAX_LIST_TEXT);
}

static void loadListItems() {
  g_list.count = 0;
  g_list.selectedIndex = 0;
  uint8_t buf[1 + MAX_LIST_ITEMS * (1 + MAX_LIST_TEXT + 1)] = {0};
  size_t got = prefs.getBytes("list_v1", buf, sizeof(buf));
  if (got < 1) return;
  uint8_t count = buf[0];
  if (count > MAX_LIST_ITEMS) count = MAX_LIST_ITEMS;
  size_t pos = 1;
  for (uint8_t i = 0; i < count; i++) {
    if (pos + 1 + MAX_LIST_TEXT + 1 > got) break;
    g_list.items[i].done = buf[pos++];
    memcpy(g_list.items[i].text, &buf[pos], MAX_LIST_TEXT + 1);
    g_list.items[i].text[MAX_LIST_TEXT] = '\0';
    pos += (MAX_LIST_TEXT + 1);
    String t = String(g_list.items[i].text);
    sanitizeListText(t);
    if (t.length() == 0) continue;
    strncpy(g_list.items[g_list.count].text, t.c_str(), MAX_LIST_TEXT);
    g_list.items[g_list.count].text[MAX_LIST_TEXT] = '\0';
    g_list.items[g_list.count].done = g_list.items[i].done ? 1 : 0;
    g_list.count++;
  }
}

static void saveListItems() {
  uint8_t buf[1 + MAX_LIST_ITEMS * (1 + MAX_LIST_TEXT + 1)] = {0};
  buf[0] = (uint8_t)g_list.count;
  size_t pos = 1;
  for (int i = 0; i < g_list.count && i < MAX_LIST_ITEMS; i++) {
    buf[pos++] = g_list.items[i].done ? 1 : 0;
    memset(&buf[pos], 0, MAX_LIST_TEXT + 1);
    strncpy((char*)&buf[pos], g_list.items[i].text, MAX_LIST_TEXT);
    pos += (MAX_LIST_TEXT + 1);
  }
  prefs.putBytes("list_v1", buf, pos);
}

static bool listHasVisibleItems() {
  for (int i = 0; i < g_list.count; i++) {
    if (g_list.items[i].text[0]) return true;
  }
  return false;
}

static String bmKeyFor(const String& bookKey) {
  return bookKey + "_bm";
}

static void deleteBookMetadata(const String& path) {
  String key = prefKeyForBook(path);
  planetBookDeleted(key);
  prefs.remove((key + "_p").c_str());
  prefs.remove((key + "_s").c_str());
  prefs.remove((key + "_n").c_str());
  prefs.remove((key + "_d").c_str());
  if (FS.exists(planFilePath(key))) FS.remove(planFilePath(key));
  if (prefs.getString("stats_last", "") == path) prefs.remove("stats_last");
  prefs.remove(bmKeyFor(key).c_str());
  String cachePath = pageCachePathForBook(path);
  if (FS.exists(cachePath)) FS.remove(cachePath);
  String chapterPath = chapterCachePathForBook(path);
  if (FS.exists(chapterPath)) FS.remove(chapterPath);
  String quotePath = quoteMarksPathForBook(path);
  if (FS.exists(quotePath)) FS.remove(quotePath);
  if (prefs.getString("wake_path", "") == path) {
    prefs.remove("wake_path");
    prefs.putInt("wake_mode", 0);
  }
}

static void migrateBookMetadata(const String& oldPath, const String& newPath) {
  String oldKey = prefKeyForBook(oldPath);
  String newKey = prefKeyForBook(newPath);

  int progress = prefs.getInt((oldKey + "_p").c_str(), -1);
  if (progress >= 0) {
    prefs.putInt((newKey + "_p").c_str(), progress);
    prefs.remove((oldKey + "_p").c_str());
  }

  uint64_t stats = prefs.getULong64((oldKey + "_s").c_str(), 0);
  if (stats != 0) {
    prefs.putULong64((newKey + "_s").c_str(), stats);
    prefs.remove((oldKey + "_s").c_str());
  }
  if (prefs.getInt((oldKey + "_n").c_str(), 0) == 1) {
    prefs.putInt((newKey + "_n").c_str(), 1);
    prefs.remove((oldKey + "_n").c_str());
  }
  const int planDay = prefs.getInt((oldKey + "_d").c_str(), 0);
  if (planDay != 0) {
    prefs.putInt((newKey + "_d").c_str(), planDay);
    prefs.remove((oldKey + "_d").c_str());
  }
  if (FS.exists(planFilePath(oldKey))) FS.rename(planFilePath(oldKey), planFilePath(newKey));
  renamePlanetSite(oldKey, newKey, bookDisplayName(newPath));
  if (prefs.getString("stats_last", "") == oldPath) prefs.putString("stats_last", newPath);

  uint8_t buf[1 + MAX_BOOKMARKS * 2] = {0};
  size_t got = prefs.getBytes(bmKeyFor(oldKey).c_str(), buf, sizeof(buf));
  if (got > 0) {
    prefs.putBytes(bmKeyFor(newKey).c_str(), buf, sizeof(buf));
    prefs.remove(bmKeyFor(oldKey).c_str());
  }

  String oldCache = pageCachePathForBook(oldPath);
  String newCache = pageCachePathForBook(newPath);
  if (FS.exists(oldCache)) {
    if (FS.exists(newCache)) FS.remove(newCache);
    FS.rename(oldCache, newCache);
  }

  String oldChapter = chapterCachePathForBook(oldPath);
  String newChapter = chapterCachePathForBook(newPath);
  if (FS.exists(oldChapter)) {
    if (FS.exists(newChapter)) FS.remove(newChapter);
    FS.rename(oldChapter, newChapter);
  }

  String oldQuotes = quoteMarksPathForBook(oldPath);
  String newQuotes = quoteMarksPathForBook(newPath);
  if (FS.exists(oldQuotes)) {
    if (FS.exists(newQuotes)) FS.remove(newQuotes);
    FS.rename(oldQuotes, newQuotes);
  }

  if (prefs.getString("wake_path", "") == oldPath) {
    prefs.putString("wake_path", newPath);
  }

  if (g_reader.currentBookPath == oldPath) {
    g_reader.currentBookPath = newPath;
    g_reader.currentBookKey = newKey;
  }
}

// ============================================================================
//  Book library scan / sort
// ============================================================================
static void addFolderIfMissing(const String& folderRel) {
  if (folderRel.length() == 0) return;
  for (int i = 0; i < g_library.folderCount; i++) {
    if (strcmp(g_library.folders[i], folderRel.c_str()) == 0) return;
  }
  if (g_library.folderCount < MAX_FOLDERS) {
    strncpy(g_library.folders[g_library.folderCount], folderRel.c_str(), 63);
    g_library.folders[g_library.folderCount][63] = '\0';
    g_library.folderCount++;
  }
}

static void sortFolders() {
  for (int i = 0; i < g_library.folderCount - 1; i++) {
    for (int j = i + 1; j < g_library.folderCount; j++) {
      if (strcmp(g_library.folders[j], g_library.folders[i]) < 0) {
        char tmp[64];
        memcpy(tmp, g_library.folders[i], 64);
        memcpy(g_library.folders[i], g_library.folders[j], 64);
        memcpy(g_library.folders[j], tmp, 64);
      }
    }
  }
}

// Books first, then articles, both by name.
static bool bookComesBefore(const BookInfo& a, const BookInfo& b) {
  if (a.plan != b.plan) return a.plan;
  const bool articleA = a.size < PLANET_MIN_BOOK_BYTES, articleB = b.size < PLANET_MIN_BOOK_BYTES;
  return articleA != articleB ? articleB : strcmp(a.name, b.name) < 0;
}

static void sortBooks() {
  for (int i = 0; i < g_library.bookCount - 1; i++) {
    for (int j = i + 1; j < g_library.bookCount; j++) {
      if (bookComesBefore(g_library.books[j], g_library.books[i])) {
        BookInfo tmp = g_library.books[i];
        g_library.books[i] = g_library.books[j];
        g_library.books[j] = tmp;
      }
    }
  }
}

static void scanBooksRecursive(const String& absDir, const String& relDir) {
  File dir = FS.open(absDir);
  if (!dir || !dir.isDirectory()) return;

  File f = dir.openNextFile();
  while (f) {
    String entryName = String(f.name());
    String absPath = entryName.startsWith("/") ? entryName : (absDir + "/" + entryName);
    String leaf = lastPathComponent(absPath);

    if (f.isDirectory()) {
      String childRel = relDir.length() ? (relDir + "/" + leaf) : leaf;
      addFolderIfMissing(childRel);
      scanBooksRecursive(absPath, childRel);
    } else if (g_library.bookCount < MAX_BOOKS && absPath.endsWith(".txt")) {
      String relFile = relDir.length() ? (relDir + "/" + leaf) : leaf;
      BookInfo& b = g_library.books[g_library.bookCount];

      strncpy(b.path, absPath.c_str(), sizeof(b.path) - 1);
      b.path[sizeof(b.path) - 1] = '\0';
      strncpy(b.folder, relDir.c_str(), 63);
      b.folder[63] = '\0';

      String pretty = prettyRelativeLabel(relFile);
      strncpy(b.name, pretty.c_str(), 79);
      b.name[79] = '\0';
      b.size = f.size();
      b.plan = planYear(absPath) != 0;
      g_library.bookCount++;
    }

    f.close();
    f = dir.openNextFile();
  }

  dir.close();
}

static void loadBooks() {
  loadListItems();
  g_library.bookCount = 0;
  g_library.folderCount = 0;
  for (int i = 0; i < MAX_FOLDERS; i++) g_library.folderExpanded[i] = false;
  resetOffsetCache();
  ensureBooksDir();
  scanBooksRecursive("/books", "");
  sortFolders();
  sortBooks();

  int maxItem = g_library.bookCount + 2;
  if (g_library.selectedItem < 0) g_library.selectedItem = 0;
  if (g_library.selectedItem > maxItem) g_library.selectedItem = maxItem;
}

static bool libraryFolderExists(const String& folderRel) {
  if (folderRel.length() == 0) return true;
  for (int i = 0; i < g_library.folderCount; i++) {
    if (strcmp(g_library.folders[i], folderRel.c_str()) == 0) return true;
  }
  for (int i = 0; i < g_library.bookCount; i++) {
    if (strcmp(g_library.books[i].folder, folderRel.c_str()) == 0) return true;
  }
  return false;
}

static String libraryEntryLabel(int idx) {
  if (idx < 0 || idx >= g_library.entryCount) return "";
  switch (g_library.entryTypes[idx]) {
    case LIB_ENTRY_BACK:      return ".. Back";
    case LIB_ENTRY_FOLDER: {
      int folderIdx = g_library.entryRefs[idx];
      String prefix = isFolderExpanded(folderIdx) ? "- " : "+ ";
      return prefix + folderLeafLabel(String(g_library.folders[folderIdx]));
    }
    case LIB_ENTRY_BOOKS:     return "Books";
    case LIB_ENTRY_BOOK:      return bookLeafLabel(g_library.entryRefs[idx]);
    case LIB_ENTRY_BOOKMARKS: return "Bookmarks";
    case LIB_ENTRY_LIST:      return "List";
    case LIB_ENTRY_APPS:      return "Apps";
    case LIB_ENTRY_PLANET:    return "Leseplanet";
    case LIB_ENTRY_PIG:       return "Pig";
    case LIB_ENTRY_SETTINGS:  return "Settings";
    case LIB_ENTRY_ABOUT:     return "Device";
    case LIB_ENTRY_UPLOAD:    return "Upload";
  }
  return "";
}

static void buildLibraryEntries() {
  g_library.entryCount = 0;

  if (g_library.booksFolderMode) {
    for (int i = 0; i < g_library.bookCount && g_library.entryCount < MAX_LIBRARY_ENTRIES; i++) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_BOOK;
      g_library.entryRefs[g_library.entryCount] = i;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
  } else if (g_library.appsMode) {
    static const LibraryEntryType apps[] = {LIB_ENTRY_PLANET, LIB_ENTRY_PIG};
    for (LibraryEntryType app : apps) {
      g_library.entryTypes[g_library.entryCount] = app;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
  } else {
    if (g_library.bookCount > 0 && g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_BOOKS;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }

    for (int i = 0; i < g_library.folderCount && g_library.entryCount < MAX_LIBRARY_ENTRIES; i++) {
      String folderRel = String(g_library.folders[i]);
      if (!areFolderAncestorsExpanded(folderRel)) continue;

      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_FOLDER;
      g_library.entryRefs[g_library.entryCount] = i;
      g_library.entryDepths[g_library.entryCount] = folderDepth(folderRel);
      g_library.entryCount++;
    }

    for (int i = 0; i < g_library.bookCount && g_library.entryCount < MAX_LIBRARY_ENTRIES; i++) {
      String folderRel = String(g_library.books[i].folder);
      if (folderRel.length() == 0) continue;
      if (!areFolderAncestorsExpanded(folderRel)) continue;
      bool folderOpen = false;
      for (int f = 0; f < g_library.folderCount; f++) {
        if (String(g_library.folders[f]) == folderRel) {
          folderOpen = g_library.folderExpanded[f];
          break;
        }
      }
      if (!folderOpen) continue;

      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_BOOK;
      g_library.entryRefs[g_library.entryCount] = i;
      g_library.entryDepths[g_library.entryCount] = folderDepth(folderRel) + 1;
      g_library.entryCount++;
    }

    if (listHasVisibleItems() && g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_LIST;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
    if (g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_APPS;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
    if (g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_ABOUT;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
    if (g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_SETTINGS;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
    if (g_library.entryCount < MAX_LIBRARY_ENTRIES) {
      g_library.entryTypes[g_library.entryCount] = LIB_ENTRY_UPLOAD;
      g_library.entryRefs[g_library.entryCount] = -1;
      g_library.entryDepths[g_library.entryCount] = 0;
      g_library.entryCount++;
    }
  }

  if (g_library.selectedItem < 0) g_library.selectedItem = 0;
  if (g_library.selectedItem >= g_library.entryCount) g_library.selectedItem = max(0, g_library.entryCount - 1);
}

// ============================================================================
//  Typography normalization / UTF-8 helpers / bookmark labels
// ============================================================================
static inline bool isUtf8ContinuationByte(uint8_t b) {
  return (b & 0xC0) == 0x80;
}

static int utf8CharLenFromLead(uint8_t b) {
  if (b < 0x80) return 1;
  if ((b & 0xE0) == 0xC0) return 2;
  if ((b & 0xF0) == 0xE0) return 3;
  if ((b & 0xF8) == 0xF0) return 4;
  return 1;
}

static int utf8SafeCharLenAt(const String& s, int index) {
  if (index < 0 || index >= (int)s.length()) return 0;
  uint8_t b0 = (uint8_t)s[index];
  int len = utf8CharLenFromLead(b0);
  if (index + len > (int)s.length()) return 1;
  for (int i = 1; i < len; i++) {
    if (!isUtf8ContinuationByte((uint8_t)s[index + i])) return 1;
  }
  return len;
}

static String utf8CharAt(const String& s, int index) {
  int len = utf8SafeCharLenAt(s, index);
  if (len <= 0) return String("");
  return s.substring(index, index + len);
}

static bool isBreakableWhitespaceChar(const String& ch) {
  return ch == " " || ch == "\n" || ch == "\t";
}

static bool isBreakablePunctuationChar(const String& ch) {
  return ch == "." || ch == "," || ch == ";" || ch == ":" || ch == "!" || ch == "?" ||
         ch == ")" || ch == "]" || ch == "}" || ch == "-" || ch == "/";
}

static String normalizeTypography(const String& in) {

  String out;
  out.reserve(in.length() + 8);
  size_t i = 0;

  while (i < in.length()) {
    uint8_t b0 = (uint8_t)in[i];

    // UTF-8 BOM
    if (i == 0 && b0 == 0xEF && i + 2 < in.length() &&
        (uint8_t)in[i + 1] == 0xBB && (uint8_t)in[i + 2] == 0xBF) {
      i += 3;
      continue;
    }

    // Non-breaking space -> normal space
    if (b0 == 0xC2 && i + 1 < in.length() && (uint8_t)in[i + 1] == 0xA0) {
      out += ' ';
      i += 2;
      continue;
    }

    if (b0 == 0xC2 && i + 1 < in.length()) {
      uint8_t b1 = (uint8_t)in[i + 1];
      if (b1 == 0xAB || b1 == 0xBB || b1 == 0x93 || b1 == 0x94 || b1 == 0x84) { out += '"'; i += 2; continue; }
      if (b1 == 0x91 || b1 == 0x92 || b1 == 0x82) { out += '\''; i += 2; continue; }
    }

    if (b0 == 0xE2 && i + 2 < in.length()) {
      uint8_t b1 = (uint8_t)in[i + 1];
      uint8_t b2 = (uint8_t)in[i + 2];
      if (b1 == 0x80) {
        if (b2 == 0x98 || b2 == 0x99 || b2 == 0x9A || b2 == 0x9B) { out += '\''; i += 3; continue; }
        if (b2 == 0x9C || b2 == 0x9D || b2 == 0x9E || b2 == 0x9F || b2 == 0xB9 || b2 == 0xBA) { out += '"'; i += 3; continue; }
        if (b2 == 0x93 || b2 == 0x94 || b2 == 0x95) { out += '-'; i += 3; continue; }
        if (b2 == 0xA6) { out += "..."; i += 3; continue; }
      }
    }

    out += (char)b0;
    i++;
  }

  return out;
}

// -------- Text compaction (storage optimization) --------
// Streaming compactor: uploads arrive in chunks, so whitespace state must be
// carried across chunk boundaries. (The old per-chunk compactText() trimmed
// trailing spaces/newlines at the end of every chunk, which glued words
// together, e.g. "Anhaengern entgegenrufen" -> "Anhaengernentgegenrufen".)
//  - runs of spaces/tabs collapse to one space
//  - at most one empty line between paragraphs
//  - whitespace at the start/end of the file and around line breaks is
//    dropped (pending whitespace is only written once the next visible
//    character arrives)
struct TextCompactor {
  bool started = false;
  bool pendingSpace = false;
  uint8_t pendingNewlines = 0;

  void reset() {
    started = false;
    pendingSpace = false;
    pendingNewlines = 0;
  }

  String feed(const String& in) {
    String out;
    out.reserve(in.length() + 2);
    for (size_t i = 0; i < in.length(); i++) {
      char c = in[i];
      if (c == '\r') continue;
      if (c == '\t') c = ' ';
      if (c == '\n') {
        pendingSpace = false;
        if (pendingNewlines < 2) pendingNewlines++;
        continue;
      }
      if (c == ' ') {
        if (pendingNewlines == 0) pendingSpace = true;
        continue;
      }
      if (started) {
        if (pendingNewlines == 1) out += '\n';
        else if (pendingNewlines >= 2) out += "\n\n";
        else if (pendingSpace) out += ' ';
      }
      pendingNewlines = 0;
      pendingSpace = false;
      started = true;
      out += c;
    }
    return out;
  }
};

static TextCompactor g_webCompactor;
static TextCompactor g_serialCompactor;

// Length of the longest prefix of `s` that does not end in the middle of a
// UTF-8 character, so multi-byte characters are never split between chunks.
static int utf8CompletePrefixLen(const String& s) {
  int len = (int)s.length();
  for (int back = 1; back <= 4 && back <= len; back++) {
    uint8_t b = (uint8_t)s[len - back];
    if ((b & 0xC0) == 0x80) continue;  // continuation byte, keep looking
    int need = 1;
    if ((b & 0xE0) == 0xC0) need = 2;
    else if ((b & 0xF0) == 0xE0) need = 3;
    else if ((b & 0xF8) == 0xF0) need = 4;
    return (back < need) ? (len - back) : len;  // incomplete -> hold back
  }
  return len;
}

static inline bool isBookmarkLabelWordChar(char c) {
  return (c >= '0' && c <= '9') ||
         (c >= 'A' && c <= 'Z') ||
         (c >= 'a' && c <= 'z') ||
         ((uint8_t)c >= 128);
}

static String readBookmarkLabelAtOffset(File& f, uint32_t off, int page) {
  if (!f.seek(off)) return String("p. ") + String(page + 1);

  String label;
  label.reserve(80);

  const int maxWords = 5;
  const int maxChars = 44;
  int words = 0;
  int scanned = 0;
  bool inWord = false;
  bool pendingSpace = false;

  while (f.available() && scanned < 240) {
    char c = (char)f.read();
    scanned++;

    if (c == '\r') continue;
    if (c == '\n' || c == '\t') c = ' ';

    if (isBookmarkLabelWordChar(c)) {
      if (!inWord) {
        if (words >= maxWords) break;
        if (pendingSpace && label.length() > 0 && label.length() < maxChars) label += ' ';
        pendingSpace = false;
        inWord = true;
      }
      if (label.length() < maxChars) label += c;
      continue;
    }

    if (c == ' ') {
      if (inWord) {
        words++;
        inWord = false;
        pendingSpace = (words < maxWords);
        if (words >= maxWords) break;
      }
      continue;
    }

    if (inWord && label.length() < maxChars) {
      label += c;
    }
  }

  if (inWord) words++;
  label.trim();
  if (label.length() == 0) label = "Page";
  label += " - p. ";
  label += String(page + 1);
  return label;
}

// ============================================================================
//  Progress / bookmarks storage
// ============================================================================
static inline void resetSaveThrottle() {
  g_reader.lastSaveMs = 0;
  g_reader.lastSavedPage = -1;
}

static void saveProgressThrottled(bool force = false) {
  if (g_reader.currentBookKey.length() == 0) return;

  if (!force) {
    if (g_reader.pageIndex == g_reader.lastSavedPage) return;
    uint32_t now = millis();
    if (g_reader.lastSaveMs != 0 && (now - g_reader.lastSaveMs) < SAVE_EVERY_MS) return;
  }

  prefs.putInt((g_reader.currentBookKey + "_p").c_str(), g_reader.pageIndex);
  g_reader.lastSaveMs = millis();
  g_reader.lastSavedPage = g_reader.pageIndex;
}

static uint8_t loadBookmarksForKey(const String& bookKey, uint16_t outPages[MAX_BOOKMARKS], uint32_t outOffsets[MAX_BOOKMARKS]) {
  const size_t NEW_SIZE = 1 + MAX_BOOKMARKS * 6;
  uint8_t buf[NEW_SIZE] = {0};
  size_t got = prefs.getBytes(bmKeyFor(bookKey).c_str(), buf, sizeof(buf));
  if (got < 1) return 0;

  uint8_t count = buf[0];
  if (count > MAX_BOOKMARKS) count = MAX_BOOKMARKS;

  bool hasOffsets = (got >= (size_t)(1 + count * 6));
  if (hasOffsets) {
    for (uint8_t i = 0; i < count; i++) {
      size_t base = 1 + (size_t)i * 6;
      outPages[i] = (uint16_t)(buf[base + 0] | (buf[base + 1] << 8));
      outOffsets[i] = (uint32_t)buf[base + 2] |
                      ((uint32_t)buf[base + 3] << 8) |
                      ((uint32_t)buf[base + 4] << 16) |
                      ((uint32_t)buf[base + 5] << 24);
    }
  } else {
    for (uint8_t i = 0; i < count; i++) {
      size_t base = 1 + (size_t)i * 2;
      outPages[i] = (uint16_t)(buf[base + 0] | (buf[base + 1] << 8));
      outOffsets[i] = 0xFFFFFFFFUL;
    }
  }
  return count;
}

static void saveBookmarksForKey(const String& bookKey, const uint16_t pages[MAX_BOOKMARKS], const uint32_t offsets[MAX_BOOKMARKS], uint8_t count) {
  if (count > MAX_BOOKMARKS) count = MAX_BOOKMARKS;
  const size_t BUF_SIZE = 1 + MAX_BOOKMARKS * 6;
  uint8_t buf[BUF_SIZE] = {0};
  buf[0] = count;
  for (uint8_t i = 0; i < count; i++) {
    size_t base = 1 + (size_t)i * 6;
    uint16_t page = pages[i];
    uint32_t off = offsets[i];
    buf[base + 0] = (uint8_t)(page & 0xFF);
    buf[base + 1] = (uint8_t)((page >> 8) & 0xFF);
    buf[base + 2] = (uint8_t)(off & 0xFF);
    buf[base + 3] = (uint8_t)((off >> 8) & 0xFF);
    buf[base + 4] = (uint8_t)((off >> 16) & 0xFF);
    buf[base + 5] = (uint8_t)((off >> 24) & 0xFF);
  }
  prefs.putBytes(bmKeyFor(bookKey).c_str(), buf, 1 + count * 6);
}

static const char* addBookmarkForCurrentBook() {
  if (g_reader.currentBookKey.length() == 0) return nullptr;

  uint16_t pages[MAX_BOOKMARKS];
  uint32_t offsets[MAX_BOOKMARKS];
  uint8_t count = loadBookmarksForKey(g_reader.currentBookKey, pages, offsets);

  for (uint8_t i = 0; i < count; i++) {
    if ((int)pages[i] == g_reader.pageIndex) return "Bookmark exists";
  }

  uint32_t currentOffset = g_reader.lastPageStartOffset;

  if (count < MAX_BOOKMARKS) {
    pages[count] = (uint16_t)g_reader.pageIndex;
    offsets[count] = currentOffset;
    count++;
  } else {
    for (uint8_t i = 1; i < MAX_BOOKMARKS; i++) {
      pages[i - 1] = pages[i];
      offsets[i - 1] = offsets[i];
    }
    pages[MAX_BOOKMARKS - 1] = (uint16_t)g_reader.pageIndex;
    offsets[MAX_BOOKMARKS - 1] = currentOffset;
    count = MAX_BOOKMARKS;
  }

  for (uint8_t i = 0; i < count; i++) {
    for (uint8_t j = i + 1; j < count; j++) {
      if (pages[j] < pages[i]) {
        uint16_t tp = pages[i];
        pages[i] = pages[j];
        pages[j] = tp;
        uint32_t to = offsets[i];
        offsets[i] = offsets[j];
        offsets[j] = to;
      }
    }
  }

  saveBookmarksForKey(g_reader.currentBookKey, pages, offsets, count);
  if (g_reader.file) savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
  return "Bookmark saved";
}

// ============================================================================
//  Battery
// ============================================================================
#if HAS_BATTERY
static inline void adcSetupOnce() {
  pinMode(BAT_ADC_IN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_IN, ADC_11db);
}

static int cmpUint16(const void* a, const void* b) {
  uint16_t aa = *(const uint16_t*)a;
  uint16_t bb = *(const uint16_t*)b;
  if (aa < bb) return -1;
  if (aa > bb) return 1;
  return 0;
}

static inline float clampf(float x, float lo, float hi) {
  if (x < lo) return lo;
  if (x > hi) return hi;
  return x;
}

static uint32_t readAdcMilliVoltsStable() {
  pinMode(BAT_ADC_CTRL, OUTPUT);
  digitalWrite(BAT_ADC_CTRL, LOW);
  delay(12);

  (void)analogReadMilliVolts(BAT_ADC_IN);
  delay(3);
  (void)analogReadMilliVolts(BAT_ADC_IN);
  delay(3);

  const int N = 21;
  uint16_t vals[N];
  for (int i = 0; i < N; i++) {
    vals[i] = (uint16_t)analogReadMilliVolts(BAT_ADC_IN);
    delay(2);
  }

  pinMode(BAT_ADC_CTRL, INPUT);
  qsort(vals, N, sizeof(vals[0]), cmpUint16);

  uint32_t sum = 0;
  for (int i = 3; i < (N - 3); i++) sum += vals[i];
  return sum / (uint32_t)(N - 6);
}

static float readBatteryVoltageRaw() {
  uint32_t mv = readAdcMilliVoltsStable();
  float v = ((float)mv / 1000.0f) * 2.0f;
  v *= g_battery.calibrationFactor;
  return v;
}

static int batteryPercentFromOCV(float v) {
  struct BatPoint { float v; int pct; };
  static const BatPoint lut[] = {
    {4.20f, 100}, {4.15f, 95}, {4.11f, 90}, {4.08f, 85},
    {4.05f, 80},  {4.02f, 75}, {3.99f, 70}, {3.96f, 62},
    {3.93f, 55},  {3.90f, 48}, {3.87f, 40}, {3.84f, 32},
    {3.81f, 24},  {3.78f, 18}, {3.75f, 13}, {3.72f, 9},
    {3.69f, 6},   {3.65f, 4},  {3.55f, 2},  {3.40f, 0}
  };

  if (v >= lut[0].v) return 100;
  const int n = (int)(sizeof(lut) / sizeof(lut[0]));
  if (v <= lut[n - 1].v) return 0;

  for (int i = 0; i < n - 1; i++) {
    float vHi = lut[i].v;
    float vLo = lut[i + 1].v;
    int pHi = lut[i].pct;
    int pLo = lut[i + 1].pct;
    if (v <= vHi && v >= vLo) {
      float t = (v - vLo) / (vHi - vLo);
      int pct = (int)(pLo + t * (float)(pHi - pLo) + 0.5f);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      return pct;
    }
  }
  return 0;
}

static void updateBatteryCached(bool force = false) {
  uint32_t now = millis();
  if (!force && (now - g_battery.lastMs) < BAT_CACHE_MS) return;
  g_battery.lastMs = now;

  float raw = readBatteryVoltageRaw();
  bool valid = (raw > 2.8f && raw < 4.5f);
  g_battery.valid = valid;
  if (!valid) return;

  g_battery.rawV = raw;
  if (g_battery.filteredV <= 0.0f) {
    g_battery.filteredV = raw;
  } else {
    const float alpha = 0.22f;
    g_battery.filteredV = (alpha * raw) + ((1.0f - alpha) * g_battery.filteredV);
  }
  g_battery.filteredV = clampf(g_battery.filteredV, 3.0f, 4.25f);
  g_battery.pctRaw = batteryPercentFromOCV(g_battery.filteredV);

  if (force) {
    g_battery.pctShown = g_battery.pctRaw;
  } else {
    if (g_battery.pctRaw < g_battery.pctShown) {
      if ((g_battery.pctShown - g_battery.pctRaw) >= 1) g_battery.pctShown--;
    } else if (g_battery.pctRaw > g_battery.pctShown + 2) {
      g_battery.pctShown++;
    }
  }

  if (g_battery.pctShown < 0) g_battery.pctShown = 0;
  if (g_battery.pctShown > 100) g_battery.pctShown = 100;

  if (!g_battery.low && g_battery.pctShown <= 8) g_battery.low = true;
  else if (g_battery.low && g_battery.pctShown >= 12) g_battery.low = false;
}

static void drawBatteryTopRight() {
  updateBatteryCached(false);

  int pct = g_battery.valid ? g_battery.pctShown : 0;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;

  const int iconW = 18;
  const int iconH = 9;
  int xIcon = SCREEN_W - MARGIN_X - iconW - 2;
  int yIcon = 2;

  gfx.drawRect(xIcon, yIcon, iconW, iconH, 1);
  gfx.fillRect(xIcon + iconW, yIcon + 2, 2, iconH - 4, 1);

  int innerW = iconW - 2;
  int fillW = (innerW * pct) / 100;
  if (fillW > 0) gfx.fillRect(xIcon + 1, yIcon + 1, fillW, iconH - 2, 1);
  if (g_battery.low && pct > 0) gfx.drawLine(xIcon + 3, yIcon + 2, xIcon + 3, yIcon + iconH - 3, 0);

  u8g2.setFont(u8g2_font_6x10_tf);
  char buf[8];
  if (g_battery.valid) snprintf(buf, sizeof(buf), "%d%%", pct);
  else snprintf(buf, sizeof(buf), "--");
  int wTxt = u8g2.getUTF8Width(buf);
  u8g2.setCursor(xIcon - 4 - wTxt, yIcon + 8);
  u8g2.print(buf);
  u8g2.setFont(MAIN_FONT);
}
#endif

// ============================================================================
//  Drawing primitives
// ============================================================================
static void beginPageCanvas(bool clearMem = true) {
  if (clearMem) display.clearMemory();
  display.landscape();
  u8g2.setFontMode(1);
  u8g2.setForegroundColor(1);
  u8g2.setBackgroundColor(0);
}

static void prepareMenuFrame() {
  bool doFull = (menuDrawsSinceFull >= MENU_FULL_REFRESH_EVERY);
  if (doFull) {
    display.fastmodeOff();
    display.clear();
    menuDrawsSinceFull = 0;
  } else {
    display.fastmodeOn();
  }
  beginPageCanvas();
  menuDrawsSinceFull++;
}

static void drawCenter(const char* a, const char* b = nullptr) {
  display.fastmodeOff();
  display.clear();
  beginPageCanvas();
  u8g2.setFont(MAIN_FONT);

  const int lineH = 16;
  int y = (SCREEN_H / 2) - lineH / 2;
  if (b) y -= lineH / 2;

  int wA = u8g2.getUTF8Width(a);
  u8g2.setCursor((SCREEN_W - wA) / 2, y);
  u8g2.print(a);

  if (b) {
    y += lineH;
    int wB = u8g2.getUTF8Width(b);
    u8g2.setCursor((SCREEN_W - wB) / 2, y);
    u8g2.print(b);
  }
  display.update();
}


static void showToast(const String& msg) {
  g_toast.msg = msg;
  g_toast.untilMs = millis() + TOAST_MS;
}

static void drawToastIfActive() {
  if (g_toast.untilMs == 0) return;
  if ((int32_t)(millis() - g_toast.untilMs) > 0) {
    g_toast.untilMs = 0;
    g_toast.msg = "";
    return;
  }

  const int yTop = SCREEN_H - STATUS_H;
  gfx.fillRect(0, yTop, SCREEN_W, STATUS_H, 0);


  u8g2.setFont(u8g2_font_6x10_tf);
  int textY = SCREEN_H - 1;
  u8g2.setCursor(MARGIN_X, textY);
  u8g2.print(g_toast.msg.c_str());
  u8g2.setFont(MAIN_FONT);
}

// ============================================================================
//  Pagination / text layout
// ============================================================================
static void trimTrailingSpaces(String& s) {
  while (s.length() > 0 && s[s.length() - 1] == ' ') {
    s.remove(s.length() - 1);
  }
}

static void trimLeadingSpaces(String& s) {
  while (s.length() > 0 && s[0] == ' ') {
    s.remove(0, 1);
  }
}

static bool lineEndsWithSpace(const String& s) {
  return s.length() > 0 && s[s.length() - 1] == ' ';
}

// ============================================================================
//  Pagination / text layout
// ============================================================================
static uint32_t readPageFromFile(File& f, uint32_t startPos, bool draw, String* outText) {
  f.seek(startPos);
  u8g2.setFont(MAIN_FONT);
  const LayoutMetrics& m = getMetrics();

  int cursorY = TOP_PAD + m.ascent;
  int linesUsed = 0;

  String line;
  String token;
  line.reserve(96);
  token.reserve(48);

  uint32_t lineStartPos = startPos;
  uint32_t tokenStartPos = startPos;
  // A day of a reading plan ends before the file does
  const bool isDay = &f == &g_reader.file && g_reader.endOffset > 0;
  const uint32_t limit = isDay ? g_reader.endOffset : 0xFFFFFFFFUL;

  auto flushLine = [&](const String& toPrint) {
    String printable = toPrint;
    trimTrailingSpaces(printable);

    if (draw) {
      const bool heading = isDay && lineStartPos < g_reader.boldUntil;
      if (heading) u8g2.setFont(BOLD_FONT);
      u8g2.setCursor(MARGIN_X, cursorY);
      u8g2.print(printable.c_str());
      if (heading) u8g2.setFont(MAIN_FONT);
      cursorY += m.lineH;
    }
    if (outText) {
      String t = printable;
      t.trim();
      (*outText) += t;
      (*outText) += "\n";
    }
    linesUsed++;
  };

  auto safeReturn = [&](uint32_t off) -> uint32_t {
    if (off <= startPos) off = startPos + 1;
    size_t sz = f.size();
    if (sz > 0 && off > sz) off = sz;
    if (off > limit) off = limit;
    return off;
  };

  auto hardBreakToken = [&](String& t, uint32_t& tStartPos) -> uint32_t {
    while (t.length() > 0) {
      String chunk;
      chunk.reserve(32);
      int i = 0;
      while (i < (int)t.length()) {
        int clen = utf8SafeCharLenAt(t, i);
        if (clen <= 0) break;
        String candidate = chunk + t.substring(i, i + clen);
        if (u8g2.getUTF8Width(candidate.c_str()) > m.maxWidth) break;
        chunk = candidate;
        i += clen;
      }
      if (chunk.length() == 0) {
        int clen = utf8SafeCharLenAt(t, 0);
        if (clen <= 0) clen = 1;
        chunk = t.substring(0, clen);
      }
      flushLine(chunk);
      if (linesUsed >= m.maxLines) return safeReturn(tStartPos + (uint32_t)chunk.length());
      t.remove(0, chunk.length());
      tStartPos += (uint32_t)chunk.length();
    }
    return 0;
  };

  auto appendTokenToLine = [&](String& t, uint32_t tPos) -> uint32_t {
    if (t.length() == 0) return 0;

    if (line.length() == 0) {
      trimLeadingSpaces(t);
      if (t.length() == 0) return 0;
      if (u8g2.getUTF8Width(t.c_str()) > m.maxWidth) {
        return hardBreakToken(t, tPos);
      }
      line = t;
      lineStartPos = tPos;
      t = "";
      return 0;
    }

    trimLeadingSpaces(t);
    if (t.length() == 0) return 0;

    String candidate = line + t;
    if (u8g2.getUTF8Width(candidate.c_str()) > m.maxWidth) {
      trimTrailingSpaces(line);
      flushLine(line);
      if (linesUsed >= m.maxLines) return safeReturn(tPos);

      if (u8g2.getUTF8Width(t.c_str()) > m.maxWidth) {
        return hardBreakToken(t, tPos);
      } else {
        line = t;
        lineStartPos = tPos;
      }
    } else {
      line = candidate;
    }

    t = "";
    return 0;
  };

  while (f.available() && linesUsed < m.maxLines) {
    uint32_t charPos = f.position();
    if (charPos >= limit) break;
    char c = (char)f.read();
    if (c == '\r') continue;

    String ch;
    ch += c;

    if (c == '\n') {
      uint32_t forcedNext = appendTokenToLine(token, tokenStartPos);
      if (forcedNext != 0) return forcedNext;
      flushLine(line);
      if (linesUsed >= m.maxLines) return safeReturn(f.position());
      line = "";
      lineStartPos = f.position();
      continue;
    }

    if (c == '\t') ch = " ";

    if (isBreakableWhitespaceChar(ch)) {
      uint32_t forcedNext = appendTokenToLine(token, tokenStartPos);
      if (forcedNext != 0) return forcedNext;
      if (line.length() > 0 && !lineEndsWithSpace(line)) line += " ";
      continue;
    }

    if (token.length() == 0) tokenStartPos = charPos;
    token += ch;

    if (isBreakablePunctuationChar(ch)) {
      uint32_t forcedNext = appendTokenToLine(token, tokenStartPos);
      if (forcedNext != 0) return forcedNext;
    }
  }

  uint32_t forcedNext = appendTokenToLine(token, tokenStartPos);
  if (forcedNext != 0) return forcedNext;

  if (linesUsed < m.maxLines && line.length() > 0) {
    trimTrailingSpaces(line);
    flushLine(line);
  }

  return safeReturn(f.position());
}

static uint32_t buildNextOffsetFor(File& f, uint32_t startPos) {
  return readPageFromFile(f, startPos, false, nullptr);
}

static uint32_t buildNextOffset(uint32_t startPos) {
  uint32_t next = readPageFromFile(g_reader.file, startPos, false, nullptr);
  if (!g_reader.file.available()) g_reader.eofReached = true;
  return next;
}

static uint32_t pageOffsetForPage(File& f, const String& path, int page) {
  if (page < 0) page = 0;

  int cachedPage = 0;
  uint32_t cachedOffset = 0;
  if (!lookupOffsetCache(path, page, cachedPage, cachedOffset)) {
    cachedPage = 0;
    cachedOffset = 0;
  }

  uint32_t off = cachedOffset;
  for (int p = cachedPage; p < page; p++) {
    uint32_t next = buildNextOffsetFor(f, off);
    if (next == off) break;
    off = next;
    storeOffsetCache(path, p + 1, off);
  }

  storeOffsetCache(path, page, off);
  return off;
}

// True if everything from `off` to the end of the file is whitespace
// (or `off` is already at/after the end). Used so that trailing blank
// lines never produce an empty extra page.
static bool onlyWhitespaceFrom(File& f, uint32_t off) {
  size_t sz = f.size();
  if (&f == &g_reader.file && g_reader.endOffset > 0) sz = g_reader.endOffset;
  if (off >= sz) return true;
  if (sz - off > 512) return false;
  f.seek(off);
  while (f.available() && off++ < sz) {
    int c = f.read();
    if (c != ' ' && c != '\n' && c != '\r' && c != '\t') return false;
  }
  return true;
}

static void ensureOffsetsUpTo(int targetPage) {
  bool addedOffsets = false;
  while (!g_reader.eofReached && g_reader.knownPages <= targetPage && g_reader.knownPages < MAX_PAGES) {
    uint32_t start = g_reader.pageOffsets[g_reader.knownPages - 1];
    uint32_t next = buildNextOffset(start);
    // The page starting at `start` already reaches the end of the book:
    // there is no further page (previously an empty "phantom" page at
    // offset == file size was added here, which made the reader jump back
    // to page 1 instead of detecting the end of the book).
    if (next <= start || onlyWhitespaceFrom(g_reader.file, next)) {
      g_reader.eofReached = true;
      break;
    }
    g_reader.pageOffsets[g_reader.knownPages] = next;
    if (!planActive()) storeOffsetCache(g_reader.currentBookPath, g_reader.knownPages, next);
    g_reader.knownPages++;
    addedOffsets = true;
  }

  if (g_reader.pageIndex >= g_reader.knownPages) g_reader.pageIndex = g_reader.knownPages - 1;
  if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;

  if (addedOffsets && (g_reader.knownPages % 50 == 0 || g_reader.eofReached)) {
    savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
  }
}

// ============================================================================
//  Reader open / render
// ============================================================================
static bool openBookByIndex(int idx) {
  safeCloseCurrentBook();
  if (idx < 0 || idx >= g_library.bookCount) return false;

  String path = String(g_library.books[idx].path);
  File f = FS.open(path, "r");
  if (!f || f.isDirectory()) {
    if (f) f.close();
    return false;
  }

  g_reader.file = f;
  g_reader.currentBookKey = prefKeyForBook(path);
  g_reader.currentBookPath = path;
  g_reader.knownPages = 1;
  g_reader.pageOffsets[0] = 0;
  g_reader.eofReached = false;
  g_reader.endOffset = 0;
  g_reader.boldUntil = 0;
  g_reader.pageTurnsSinceFull = 0;
  if (openPlan()) {
    syncWakeState(true);
    return true;
  }
  loadPageOffsetCacheForBook(path, g_reader.file.size());
  if (!loadChaptersForBook(path, g_reader.file.size())) {
    buildChaptersForBook();
  }
  g_reader.pageIndex = prefs.getInt((g_reader.currentBookKey + "_p").c_str(), 0);
  if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
  g_reader.pageTurnsSinceFull = 0;
  resetSaveThrottle();
  syncWakeState(true);

  storeOffsetCache(path, 0, 0);

  int warmTarget = g_reader.pageIndex + PREFETCH_AHEAD_PAGES;
  if (warmTarget < 1) warmTarget = 1;
  ensureOffsetsUpTo(warmTarget);
  return true;
}

static void drawStatusBar(uint32_t startOffset, uint32_t endOffset) {
  size_t total = g_reader.file.size();
  // For a reading plan everything here is about the open day
  const bool plan = planActive();
  const uint32_t from = plan ? g_plan.offsets[g_plan.day] : 0;
  if (plan) total = g_reader.endOffset - from;
  if (total == 0) total = 1;

  int pageTextW = 0;
  int pct = (int)(((uint64_t)startOffset * 100ULL) / (uint64_t)total);
  if (pct > 100) pct = 100;
  if (SHOW_PAGE_NUMBER) {
    u8g2.setFont(PAGE_FONT);
    char buf[20];
    if (plan) snprintf(buf, sizeof(buf), "%s", planShortDate(g_plan.day).c_str());
    else snprintf(buf, sizeof(buf), "%d%%", pct);
    pageTextW = u8g2.getUTF8Width(buf);
    u8g2.setCursor(SCREEN_W - MARGIN_X - pageTextW, SCREEN_H - 1);
    u8g2.print(buf);
    u8g2.setFont(MAIN_FONT);
  }

  if (g_planetNote.length() > 0) {
    // Some font settings fill the page to the last row: then one row lower
    const LayoutMetrics& m = getMetrics();
    const bool tight = m.maxLines * m.lineH - g_settings.lineGap >= SCREEN_H - STATUS_H - 1;
    gfx.drawFastHLine(0, SCREEN_H - STATUS_H - (tight ? 0 : 1), SCREEN_W, 1);
    u8g2.setFont(u8g2_font_5x7_tf);
    drawLegend((g_planetNote + " 4x:").c_str(), MARGIN_X, SCREEN_H - 1);
    u8g2.setFont(MAIN_FONT);
    return;
  }

  if (SHOW_PROGRESS_BAR) {
    const int padR = SHOW_PAGE_NUMBER ? (pageTextW + 8) : 0;
    int w = (SCREEN_W - 2 * MARGIN_X) - padR;
    if (w < 40) w = 40;

    int x0 = MARGIN_X;
    if (planetPending()) {
      // A tiny house: there's something new on the planet
      gfx.fillTriangle(x0, SCREEN_H - 5, x0 + 3, SCREEN_H - 8, x0 + 6, SCREEN_H - 5, 1);
      gfx.fillRect(x0 + 1, SCREEN_H - 4, 5, 3, 1);
      gfx.drawFastVLine(x0 + 3, SCREEN_H - 3, 2, 0);
      x0 += 11;
      w -= 11;
    }
    if (plan) {
      drawPlanBox(x0, SCREEN_H - 8, 7, planDone(g_plan.day));
      x0 += 11;
      w -= 11;
    }
    if (pageHasQuote(startOffset, endOffset)) {
      // Quotation marks: this page was saved
      for (int i = 0; i < 2; i++, x0 += 4) {
        gfx.fillRect(x0, SCREEN_H - 7, 3, 3, 1);
        gfx.drawPixel(x0 + 2, SCREEN_H - 4, 1);
        gfx.drawPixel(x0 + 1, SCREEN_H - 3, 1);
      }
      x0 += 3;
      w -= 11;
    }
    int yTop = SCREEN_H - 7;
    int barH = 4;
    int filled = (int)(((startOffset - from) * (uint64_t)w) / (uint32_t)total);
    if (filled < 0) filled = 0;
    if (filled > w) filled = w;

    gfx.drawRect(x0, yTop, w, barH, 1);
    if (filled > 0) gfx.fillRect(x0 + 1, yTop + 1, max(0, filled - 2), barH - 2, 1);
  }
}

static void renderCurrentPage() {
  if (!g_reader.file && !reopenCurrentBookIfNeeded()) {
    drawCenter("Open failed", "Returning to library");
    delay(500);
    enterLibraryRoot(true);
    return;
  }

  if (!g_reader.file || g_reader.file.isDirectory()) {
    drawCenter("Open failed", "Returning to library");
    delay(500);
    enterLibraryRoot(true);
    return;
  }

  size_t bookSize = g_reader.file.size();
  if (bookSize == 0) {
    drawCenter("Book empty", "Returning to library");
    delay(500);
    enterLibraryRoot(true);
    return;
  }

  ensureOffsetsUpTo(g_reader.pageIndex);
  if (g_reader.knownPages <= 0) {
    drawCenter("Book empty", "Returning to library");
    delay(500);
    enterLibraryRoot(true);
    return;
  }

  if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
  if (g_reader.pageIndex >= g_reader.knownPages) g_reader.pageIndex = g_reader.knownPages - 1;

  while (g_reader.knownPages > 1 && g_reader.pageOffsets[g_reader.knownPages - 1] >= bookSize) {
    g_reader.knownPages--;
    g_reader.eofReached = true;
  }
  if (g_reader.pageIndex >= g_reader.knownPages) g_reader.pageIndex = g_reader.knownPages - 1;

  uint32_t start = g_reader.pageOffsets[g_reader.pageIndex];
  g_reader.lastPageStartOffset = start;
  g_reader.file.seek(start);

  bool doFull = (g_reader.pageTurnsSinceFull >= FULL_REFRESH_EVERY_N_PAGES);
  if (doFull) {
    display.fastmodeOff();
    display.clear();
    g_reader.pageTurnsSinceFull = 0;
  } else {
    display.fastmodeOn();
  }

  beginPageCanvas();
  u8g2.setFont(MAIN_FONT);

  uint32_t nextOff = readPageFromFile(g_reader.file, start, true, nullptr);

  bool toastActive = (g_toast.untilMs != 0) && ((int32_t)(millis() - g_toast.untilMs) <= 0);
  if (toastActive) drawToastIfActive();
  else drawStatusBar(start, nextOff);
  display.update();
  if (mode == MODE_READER) statsPageShown(start);
}

// ============================================================================
//  Chapter detection
// ============================================================================
static const uint32_t CHAPTER_FILE_MAGIC = 0x43485046UL; // "CHPF"

static void clearChapters() {
  g_chapters.count = 0;
  g_chapters.selectedIndex = 0;
}

static String chapterCachePathForBook(const String& path) {
  return String("/ch_") + prefKeyForBook(path) + ".bin";
}

static uint8_t asciiLower(uint8_t c) {
  if (c >= 'A' && c <= 'Z') return (uint8_t)(c - 'A' + 'a');
  return c;
}

static bool isNumberLine(const String& s) {
  int n = (int)s.length();
  if (n < 1 || n > 4) return false;
  size_t i = 0;
  while (i < s.length() && s[i] >= '0' && s[i] <= '9') i++;
  size_t consumed = i;
  if (consumed == 0) return false;
  while (i < s.length() && (s[i] == '.' || s[i] == ':')) i++;
  while (i < s.length() && (s[i] == ' ' || s[i] == '\t')) i++;
  return i == s.length() && consumed >= 1 && consumed <= 4;
}

static bool isRomanNumeralLine(const String& s) {
  if ((int)s.length() < 1 || (int)s.length() > 12) return false;
  bool sawDigit = false;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c == '.' || c == ':') continue;
    if (c == 'I' || c == 'V' || c == 'X' || c == 'L' || c == 'C' || c == 'D' || c == 'M') {
      sawDigit = true;
      continue;
    }
    return false;
  }
  return sawDigit;
}

static bool isSeparatorLine(const String& s) {
  uint8_t sep = 0;
  int count = 0;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c == ' ' || c == '\t') continue;
    if (c != '*' && c != '-' && c != '=' && c != '_' && c != '~') return false;
    if (sep == 0) sep = c;
    else if (c != sep) return false;
    count++;
  }
  return count >= 3;
}

static bool isExplicitChapterPrefix(const String& s) {
  static const char* prefixes[] = {
    "kapitel ", "chapter ", "teil ", "part ", "abschnitt ", "akt ", "stueck ",
    "prolog ", "epilog ", "einleitung ", "vorspiel ", "proem "
  };
  String lower;
  lower.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) lower += (char)asciiLower((uint8_t)s[i]);
  for (size_t p = 0; p < sizeof(prefixes) / sizeof(prefixes[0]); p++) {
    if (lower.startsWith(prefixes[p])) return true;
  }
  return false;
}

static bool isAllCapsShortLine(const String& s) {
  if ((int)s.length() < 3 || (int)s.length() > 40) return false;
  bool sawLetter = false;
  bool sawAsciiLetter = false;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (c == ' ' || c == '\t' || c == '.' || c == ',' || c == ':' || c == '-') continue;
    if (c >= 'A' && c <= 'Z') { sawLetter = true; sawAsciiLetter = true; continue; }
    if (c >= 'a' && c <= 'z') return false;
    if (c >= 0x80) { sawLetter = true; continue; } // allow UTF-8 (umlauts etc.)
  }
  return sawLetter && sawAsciiLetter;
}

static bool looksLikeChapterLine(const String& s) {
  if (s.length() == 0) return false;
  if ((int)s.length() > 60) return false;
  if (isSeparatorLine(s)) return true;
  if (isExplicitChapterPrefix(s)) return true;
  if (isNumberLine(s)) return true;
  if (isRomanNumeralLine(s)) return true;
  if (isAllCapsShortLine(s)) return true;
  return false;
}

static void addChapterEntry(uint32_t offset, const String& labelIn) {
  if (g_chapters.count >= MAX_CHAPTERS) return;
  String label = labelIn;
  if (isNumberLine(labelIn)) label = String("Kapitel ") + labelIn;
  ChapterEntry& e = g_chapters.entries[g_chapters.count];
  e.offset = offset;
  size_t n = 0;
  for (size_t i = 0; i < label.length() && n < sizeof(e.label) - 1; i++) {
    e.label[n++] = label[i];
  }
  e.label[n] = '\0';
  g_chapters.count++;
}

// Scans the stored book file and writes a chapter sidecar cache file.
static void buildChaptersForBook() {
  clearChapters();
  if (!g_reader.file || g_reader.file.isDirectory()) return;

  size_t bookSize = g_reader.file.size();
  if (bookSize == 0 || bookSize > 0x400000UL) return; // skip empty / huge books

  g_reader.file.seek(0);

  String line;
  line.reserve(96);
  uint32_t lineStart = 0;
  bool atLineStart = true;

  while (g_reader.file.available()) {
    uint32_t pos = g_reader.file.position();
    char c = (char)g_reader.file.read();

    if (atLineStart) {
      lineStart = pos;
      line = "";
      atLineStart = false;
    }

    if (c == '\n') {
      // Skip the very first line of the file (usually book title / author).
      if (lineStart > 0) {
        String t = line;
        t.trim();
        if (looksLikeChapterLine(t)) addChapterEntry(lineStart, t);
      }
      atLineStart = true;
      continue;
    }

    if ((int)line.length() < 96) line += c;
  }

  // Last line without trailing newline.
  if (!atLineStart && lineStart > 0) {
    String t = line;
    t.trim();
    if (looksLikeChapterLine(t)) addChapterEntry(lineStart, t);
  }

  g_reader.file.seek(0);

  // Persist the sidecar cache.
  String cachePath = chapterCachePathForBook(g_reader.currentBookPath);
  if (g_chapters.count == 0) {
    if (FS.exists(cachePath)) FS.remove(cachePath);
    return;
  }

  File cf = FS.open(cachePath, "w");
  if (!cf) return;

  uint32_t magic = CHAPTER_FILE_MAGIC;
  uint32_t size32 = (uint32_t)bookSize;
  uint16_t count16 = (uint16_t)min(g_chapters.count, MAX_CHAPTERS);

  cf.write((const uint8_t*)&magic, sizeof(magic));
  cf.write((const uint8_t*)&size32, sizeof(size32));
  cf.write((const uint8_t*)&count16, sizeof(count16));
  for (int i = 0; i < count16; i++) {
    cf.write((const uint8_t*)&g_chapters.entries[i].offset, sizeof(uint32_t));
    cf.write((const uint8_t*)g_chapters.entries[i].label, 32);
  }
  cf.close();
}

static bool loadChaptersForBook(const String& path, size_t expectedSize) {
  clearChapters();

  String cachePath = chapterCachePathForBook(path);
  File f = FS.open(cachePath, "r");
  if (!f) return false;

  uint32_t magic = 0;
  uint32_t size32 = 0;
  uint16_t count16 = 0;

  if (f.read((uint8_t*)&magic, sizeof(magic)) != sizeof(magic)) { f.close(); return false; }
  if (f.read((uint8_t*)&size32, sizeof(size32)) != sizeof(size32)) { f.close(); return false; }
  if (f.read((uint8_t*)&count16, sizeof(count16)) != sizeof(count16)) { f.close(); return false; }

  if (magic != CHAPTER_FILE_MAGIC || size32 != (uint32_t)expectedSize ||
      count16 == 0 || count16 > MAX_CHAPTERS) {
    f.close();
    return false;
  }

  for (uint16_t i = 0; i < count16; i++) {
    uint32_t off = 0;
    if (f.read((uint8_t*)&off, sizeof(off)) != sizeof(off)) break;
    int got = f.read((uint8_t*)g_chapters.entries[i].label, 32);
    if (got != 32) break;
    g_chapters.entries[i].label[31] = '\0';
    g_chapters.entries[i].offset = off;
    g_chapters.count++;
  }
  f.close();
  return g_chapters.count > 0;
}

static int pageIndexForOffset(uint32_t off) {
  int guard = 0;
  while (!g_reader.eofReached && g_reader.knownPages < MAX_PAGES && guard < 25000) {
    uint32_t last = g_reader.pageOffsets[g_reader.knownPages - 1];
    if (last > off) break;
    uint32_t next = buildNextOffset(last);
    if (next <= last) {
      g_reader.eofReached = true;
      break;
    }
    if (g_reader.knownPages >= MAX_PAGES) break;
    g_reader.pageOffsets[g_reader.knownPages] = next;
    g_reader.knownPages++;
    if (next > off || (g_reader.knownPages % 50) == 0) {
      savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
    }
    guard++;
  }

  int p = 0;
  for (int i = 0; i < g_reader.knownPages; i++) {
    if (g_reader.pageOffsets[i] <= off) p = i;
    else break;
  }
  if (g_reader.knownPages > 0 && p >= g_reader.knownPages) p = g_reader.knownPages - 1;
  return (p < 0) ? 0 : p;
}

static void jumpToChapter(int idx) {
  if (!g_reader.file) return;
  if (idx < 0 || idx >= g_chapters.count) return;

  uint32_t off = g_chapters.entries[idx].offset;
  g_reader.pageIndex = pageIndexForOffset(off);
  if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
  g_reader.pageTurnsSinceFull = FULL_REFRESH_EVERY_N_PAGES;

  resetSaveThrottle();
  saveProgressThrottled(true);
  savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());

  mode = MODE_READER;
  renderCurrentPage();
}

static void drawChapters() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int y = drawSectionHeader("Chapters", true);

  if (g_chapters.count == 0) {
    drawMenuBulletRow(y, "No chapters", true, false, 0, false);
    display.update();
    return;
  }

  if (g_chapters.selectedIndex < 0) g_chapters.selectedIndex = 0;
  if (g_chapters.selectedIndex >= g_chapters.count) g_chapters.selectedIndex = g_chapters.count - 1;

  int visible = menuRows(y, lineH, g_chapters.count);

  int top = g_chapters.selectedIndex - (visible / 2);
  if (top < 0) top = 0;
  if (top > g_chapters.count - visible) top = max(0, g_chapters.count - visible);

  for (int i = 0; i < visible; i++) {
    int idx = top + i;
    if (idx >= g_chapters.count) break;
    String label = String(g_chapters.entries[idx].label);
    drawMenuBulletRow(y, label, idx == g_chapters.selectedIndex, idx == g_chapters.selectedIndex, 0, false);
    y += lineH;
  }

  display.update();
}

static void handleModeChapters() {
  if (g_chapters.count == 0) {
    mode = MODE_LIBRARY;
    drawLibrary();
    return;
  }

  if (btns.shortClick) {
    g_chapters.selectedIndex++;
    if (g_chapters.selectedIndex >= g_chapters.count) g_chapters.selectedIndex = 0;
    drawChapters();
    return;
  }

  if (btns.doubleClick) {
    g_chapters.selectedIndex--;
    if (g_chapters.selectedIndex < 0) g_chapters.selectedIndex = g_chapters.count - 1;
    drawChapters();
    return;
  }

  if (btns.longClick) {
    jumpToChapter(g_chapters.selectedIndex);
    return;
  }
}

// ============================================================================
//  Menu drawing
// ============================================================================
static const int UI_HEADER_TOP = 6;
static const int UI_HEADER_GAP = 6;
static const int UI_LIST_LEFT = MARGIN_X + 4;
static const int UI_DEPTH_INDENT = 10;
static const int BOOK_ICON_W = 12;
static const int LIBRARY_MARQUEE_STEP_MS = 30;
static const int LIBRARY_MARQUEE_STEP_PX = 6;
static const int LIBRARY_MARQUEE_START_DELAY_MS = 5000;
static const int LIBRARY_MARQUEE_HOLD_PX = 60;

static int drawSectionHeader(const char* title, bool bold = true) {
  (void)bold;

  u8g2.setFont(BOLD_FONT);
  int ascent = u8g2.getFontAscent();
  int yTitle = UI_HEADER_TOP + ascent - 2;

  // Library = Pala One, other screens = their own title
  const char* headerText = "";
  if (title && strcmp(title, "Library") != 0) {
    headerText = title;
  }

  u8g2.setCursor(MARGIN_X, yTitle);
  u8g2.print(headerText);

#if HAS_BATTERY
  drawBatteryTopRight();
#endif

  int lineY = yTitle + 4;
  gfx.drawFastHLine(MARGIN_X, lineY, SCREEN_W - (MARGIN_X * 2), 1);

  int contentTop = lineY + UI_HEADER_GAP + 11;

  u8g2.setFont(MAIN_FONT);
  return contentTop;
}

// How many of the wanted rows fit below the header, y being the baseline of the
// first one. If only a few pixels are missing for one more row, the rows move
// closer together, but never closer than the font needs.
static int menuRows(int y, int& lineH, int wanted) {
  const int room = SCREEN_H - BOT_PAD + u8g2.getFontDescent() - y;
  const int rows = room / lineH + 1;
  if (rows >= wanted) return max(wanted, 1);
  const int tight = room / rows;
  if (tight < u8g2.getFontAscent() - u8g2.getFontDescent()) return rows;
  lineH = tight;
  return rows + 1;
}

// Button hints in the current font. "1x:" to "4x:" become dots, one per click,
// "halten:" becomes a bar. Returns the width.
static int drawLegend(const char* text, int x, int baseline, bool draw) {
  const int start = x;
  const int top = baseline - (u8g2.getFontAscent() + 4) / 2;
  auto mark = [&](int w) {
    for (int dx = 0; draw && dx < w; dx++) {
      for (int dy = 0; dy < 4; dy++) {
        if ((dx == 0 || dx == w - 1) && (dy == 0 || dy == 3)) continue;
        gfx.drawPixel(x + dx, top + dy, 1);
      }
    }
    x += w;
  };
  bool wordStart = true;
  String words;
  auto flush = [&]() {
    if (draw) {
      u8g2.setCursor(x, baseline);
      u8g2.print(words.c_str());
    }
    x += u8g2.getUTF8Width(words.c_str());
    words = "";
  };
  while (*text) {
    const bool clicks = wordStart && text[0] >= '1' && text[0] <= '4' && text[1] == 'x' && text[2] == ':';
    const bool hold = wordStart && strncmp(text, "halten:", 7) == 0;
    if (!clicks && !hold) {
      wordStart = *text == ' ';
      words += *text++;
      continue;
    }
    while (words.length() > 0 && words[words.length() - 1] == ' ') words.remove(words.length() - 1);
    flush();
    if (x > start) x += 11;
    if (hold) {
      mark(12);
    } else {
      for (int i = text[0] - '0'; i > 0; i--) {
        mark(4);
        if (i > 1) x += 2;
      }
    }
    x += 4;
    text += hold ? 7 : 3;
    while (*text == ' ') text++;
  }
  flush();
  return x - start;
}

// Centered at the bottom, with a clear background
static void drawCenteredLegend(const char* text, int baseline, bool clear = false) {
  u8g2.setFont(u8g2_font_5x7_tf);
  const int w = drawLegend(text, 0, 0, false);
  const int x = (SCREEN_W - w) / 2;
  if (clear) gfx.fillRect(x - 4, baseline - 7, w + 8, 9, 0);
  drawLegend(text, x, baseline);
}

static void drawMenuBulletRow(int yBaseline, const String& label, bool selected, bool boldText = false, int depth = 0, bool systemItem = false, int scrollOffset, int leadIn) {
  int textX = UI_LIST_LEFT + (depth * UI_DEPTH_INDENT) + leadIn;
  if (systemItem) textX += 0;

  u8g2.setForegroundColor(1);
  u8g2.setFont(boldText ? BOLD_FONT : MAIN_FONT);
  u8g2.setCursor(textX - scrollOffset, yBaseline);
  u8g2.print(label.c_str());
  u8g2.setFont(MAIN_FONT);
}

static void splitListLabelForDisplay(const String& in, int maxWidth, String& line1, String& line2) {
  line1 = in;
  line2 = "";
  if (u8g2.getUTF8Width(in.c_str()) <= maxWidth) return;

  int bestBreak = -1;
  for (int i = 0; i < (int)in.length(); i++) {
    if (in[i] != ' ') continue;
    String left = in.substring(0, i);
    left.trim();
    if (left.length() == 0) continue;
    if (u8g2.getUTF8Width(left.c_str()) <= maxWidth) bestBreak = i;
    else break;
  }

  if (bestBreak < 0) {
    for (int i = 1; i < (int)in.length(); i++) {
      String left = in.substring(0, i);
      if (u8g2.getUTF8Width(left.c_str()) > maxWidth) {
        bestBreak = max(1, i - 1);
        break;
      }
    }
  }

  if (bestBreak < 0) return;

  line1 = in.substring(0, bestBreak);
  line1.trim();
  line2 = in.substring(bestBreak);
  line2.trim();

  while (line2.length() > 0 && u8g2.getUTF8Width(line2.c_str()) > maxWidth) {
    line2.remove(line2.length() - 1);
  }
}

static int libraryTextLeadIn(int idx) {
  if (idx < 0 || idx >= g_library.entryCount) return 0;
  return (g_library.entryTypes[idx] == LIB_ENTRY_BOOK) ? (BOOK_ICON_W + 2) : 0;
}

static const uint8_t bookIconBitmap[] PROGMEM = {
  0x7c, 0xc0,
  0xfc, 0xc0,
  0xfc, 0xc0,
  0xfc, 0xc0,
  0xff, 0xe0,
  0xff, 0xe0,
  0xff, 0xe0,
  0xff, 0xe0,
  0xff, 0xe0,
  0xc0, 0x00,
  0xff, 0xc0,
  0x7f, 0xe0,
};

static const uint8_t articleIconBitmap[] PROGMEM = {
  0x7e, 0x00,
  0xc2, 0x00,
  0xc2, 0x01,
  0x02, 0x01,
  0x7a, 0x01,
  0x02, 0x01,
  0x7a, 0x01,
  0x02, 0x01,
  0x7a, 0x01,
  0x02, 0x01,
  0x02, 0x01,
  0xfe, 0x01,
};

// Two rows in the middle are the same as their neighbours, see drawBookIcon()
static const uint8_t bibleIconBitmap[] PROGMEM = {
  0xfe, 0x03,
  0xff, 0x07,
  0xdf, 0x07,
  0xdf, 0x07,
  0x07, 0x07,
  0xdf, 0x07,
  0xdf, 0x07,
  0xdf, 0x07,
  0xff, 0x07,
  0x03, 0x00,
  0xff, 0x07,
  0xfe, 0x07,
};

static void drawBookIcon(int x, int yBaseline, int ascent, int lineH, const uint8_t* icon) {
  int yTop = yBaseline - ascent;
  if (yTop < 0) yTop = 0;
  int yB = yBaseline + 2;
  gfx.fillRect(0, yTop - 1, (uint16_t)(x + BOOK_ICON_W + 2), yB - (yTop - 1), 0);
  if (lineH > 12) {
    gfx.drawXBitmap(x, yTop, icon, BOOK_ICON_W, 12, 1);
  } else {
    // Small font: without two rows in the middle, or the next line cuts off the bottom
    gfx.drawXBitmap(x, yTop, icon, BOOK_ICON_W, 5, 1);
    gfx.drawXBitmap(x, yTop + 5, icon + 7 * 2, BOOK_ICON_W, 5, 1);
  }
}

static void drawLibrary() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  buildLibraryEntries();

  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int y = drawSectionHeader(g_library.booksFolderMode ? "Books" : g_library.appsMode ? "Apps" : "Library", true);

  int totalItems = g_library.entryCount;
  int visible = menuRows(y, lineH, totalItems);

  int top = g_library.selectedItem - (visible / 2);
  if (top < 0) top = 0;
  if (top > totalItems - visible) top = max(0, totalItems - visible);

  int mqIdx = -1;
  for (int i = 0; i < visible; i++) {
    int idx = top + i;
    if (idx >= totalItems) break;
    String label = libraryEntryLabel(idx);
    int availW = (SCREEN_W - MARGIN_X) - (UI_LIST_LEFT + (g_library.entryDepths[idx] * UI_DEPTH_INDENT) + libraryTextLeadIn(idx));
    if (idx == g_library.selectedItem && u8g2.getUTF8Width(label.c_str()) > availW) {
      mqIdx = idx;
      break;
    }
  }

  if (mqIdx != -1) {
    if (!g_library.marqueeActive || mqIdx != g_library.marqueeIdx) {
      g_library.marqueeActive = true;
      g_library.marqueeIdx = mqIdx;
      g_library.marqueeOffset = 0;
      g_library.marqueeLastMs = millis();
    }
  } else {
    g_library.marqueeActive = false;
    g_library.marqueeIdx = -1;
    g_library.marqueeOffset = 0;
  }

  for (int i = 0; i < visible; i++) {
    int idx = top + i;
    if (idx >= totalItems) break;

    String label = libraryEntryLabel(idx);
    bool isSystem = (g_library.entryTypes[idx] == LIB_ENTRY_BOOKMARKS ||
                     g_library.entryTypes[idx] == LIB_ENTRY_LIST ||
                     g_library.entryTypes[idx] == LIB_ENTRY_APPS ||
                     g_library.entryTypes[idx] == LIB_ENTRY_PLANET ||
                     g_library.entryTypes[idx] == LIB_ENTRY_PIG ||
                     g_library.entryTypes[idx] == LIB_ENTRY_SETTINGS ||
                     g_library.entryTypes[idx] == LIB_ENTRY_ABOUT ||
                     g_library.entryTypes[idx] == LIB_ENTRY_UPLOAD);
    bool isSelected = (idx == g_library.selectedItem);

    int availW = (SCREEN_W - MARGIN_X) - (UI_LIST_LEFT + (g_library.entryDepths[idx] * UI_DEPTH_INDENT) + libraryTextLeadIn(idx));
    bool tooWide = u8g2.getUTF8Width(label.c_str()) > availW;

    int scrollOffset = 0;
    if (isSelected && tooWide) scrollOffset = g_library.marqueeOffset;

    drawMenuBulletRow(y, label, isSelected, isSelected, g_library.entryDepths[idx], isSystem, scrollOffset, libraryTextLeadIn(idx));

    if (g_library.entryTypes[idx] == LIB_ENTRY_BOOK) {
      const BookInfo& book = g_library.books[g_library.entryRefs[idx]];
      drawBookIcon(UI_LIST_LEFT + (g_library.entryDepths[idx] * UI_DEPTH_INDENT), y, ascent, lineH,
                   book.plan ? bibleIconBitmap : book.size < PLANET_MIN_BOOK_BYTES ? articleIconBitmap : bookIconBitmap);
      if (book.plan && planOpenToday(String(book.path))) {
        u8g2.setFont(u8g2_font_helvR08_te);
        const int w = u8g2.getUTF8Width("offen");
        gfx.fillRect(SCREEN_W - w - 8, y - ascent, w + 8, ascent + 3, 0);
        u8g2.setCursor(SCREEN_W - w - 3, y);
        u8g2.print("offen");
        u8g2.setFont(MAIN_FONT);
      }
    }

    y += lineH;
  }

  display.update();
}

static void drawListScreen() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int y = drawSectionHeader("List", true);

  if (!listHasVisibleItems()) {
    drawMenuBulletRow(y, "No items", true, false, 0, false);
    display.update();
    return;
  }

  if (g_list.selectedIndex < 0) g_list.selectedIndex = 0;
  if (g_list.selectedIndex >= g_list.count) g_list.selectedIndex = g_list.count - 1;

  // A long selected item takes a second row
  String sel1, sel2;
  splitListLabelForDisplay(String(g_list.items[g_list.selectedIndex].text), SCREEN_W - UI_LIST_LEFT - MARGIN_X, sel1, sel2);
  const int rowsNeeded = g_list.count + (sel2.length() > 0 ? 1 : 0);
  int visibleRows = menuRows(y, lineH, rowsNeeded);

  int top = g_list.selectedIndex - 2;
  if (top > rowsNeeded - visibleRows) top = rowsNeeded - visibleRows;
  if (top < 0) top = 0;

  int rowsUsed = 0;
  for (int idx = top; idx < g_list.count; idx++) {
    if (rowsUsed >= visibleRows) break;

    String label = String(g_list.items[idx].text);
    bool selected = (idx == g_list.selectedIndex);
    String line1, line2;
    int maxWidth = SCREEN_W - UI_LIST_LEFT - MARGIN_X;

    if (selected) splitListLabelForDisplay(label, maxWidth, line1, line2);
    else {
      line1 = label;
      line2 = "";
      while (line1.length() > 0 && u8g2.getUTF8Width(line1.c_str()) > maxWidth) {
        line1.remove(line1.length() - 1);
      }
    }

    drawMenuBulletRow(y, line1, selected, selected, 0, false);
    if (g_list.items[idx].done) {
      int w1 = u8g2.getUTF8Width(line1.c_str());
      int strikeY1 = y - ((ascent - descent) / 3);
      gfx.drawFastHLine(UI_LIST_LEFT, strikeY1, w1, 1);
    }
    y += lineH;
    rowsUsed++;

    if (selected && line2.length() > 0 && rowsUsed < visibleRows) {
      u8g2.setFont(BOLD_FONT);
      u8g2.setCursor(UI_LIST_LEFT, y);
      u8g2.print(line2.c_str());
      if (g_list.items[idx].done) {
        int w2 = u8g2.getUTF8Width(line2.c_str());
        int strikeY2 = y - ((ascent - descent) / 3);
        gfx.drawFastHLine(UI_LIST_LEFT, strikeY2, w2, 1);
      }
      y += lineH;
      rowsUsed++;
      u8g2.setFont(MAIN_FONT);
    }
  }

  display.update();
}

static void drawAbout() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int lineH = (ascent - u8g2.getFontDescent()) + g_settings.lineGap + 1;
  int y = drawSectionHeader("Device", true);

  String rows[5] = {
    "Firmware " FW_VERSION,
    "1x: next / down",
    "2x: open / select",
    "3x: home",
    "halten: bookmark"
  };

  menuRows(y, lineH, 5);
  for (int i = 0; i < 5; i++) {
    u8g2.setFont(i == 0 ? BOLD_FONT : MAIN_FONT);
    drawLegend(rows[i].c_str(), MARGIN_X, y);
    y += lineH;
  }

  display.update();
}

static void drawSettings() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int y = drawSectionHeader("Settings", true);

  String rows[3];
  rows[0] = "Font size: " + String(g_settings.fontSize);
  rows[1] = "Line spacing: " + String(g_settings.lineGap);
  uint32_t s = g_settings.sleepSecs;
  String sleepLabel;
  if (s < 60) sleepLabel = String(s) + " s";
  else if (s % 60 == 0) sleepLabel = String(s / 60) + " min";
  else sleepLabel = String(s / 60) + " min " + String(s % 60) + " s";
  rows[2] = "Sleep: " + sleepLabel;

  for (int i = 0; i < 3; i++) {
    bool sel = (i == g_settingsUi.selectedIndex);
    u8g2.setFont(sel ? BOLD_FONT : MAIN_FONT);
    u8g2.setCursor(MARGIN_X, y);
    u8g2.print(rows[i].c_str());
    if (sel) {
      int w = u8g2.getUTF8Width(rows[i].c_str());
      gfx.drawFastHLine(MARGIN_X, y + 1, w, 1);
    }
    y += lineH;
  }

  display.update();
}

static void cycleSetting(int idx) {
  switch (idx) {
    case 0: {
      int next = (g_settings.fontSize == 14) ? 8 : (g_settings.fontSize + 2);
      applyFontSize(next);
      prefs.putInt("cfg_font", next);
      break;
    }
    case 1: {
      int next = g_settings.lineGap >= 4 ? 0 : (g_settings.lineGap + 1);
      g_settings.lineGap = next;
      prefs.putInt("cfg_lgap", next);
      invalidateMetrics();
      break;
    }
    case 2: {
      static const uint32_t choices[] = {30, 60, 120, 300, 600, 1800};
      uint32_t next = 30;
      for (size_t i = 0; i < 6; i++) {
        if (g_settings.sleepSecs == choices[i]) {
          next = choices[(i + 1) % 6];
          break;
        }
      }
      g_settings.sleepSecs = next;
      prefs.putInt("cfg_sleep", (int32_t)next);
      break;
    }
  }
}

static void handleModeSettings() {
  if (btns.shortClick) {
    g_settingsUi.selectedIndex++;
    if (g_settingsUi.selectedIndex > 2) g_settingsUi.selectedIndex = 0;
    drawSettings();
    return;
  }
  if (btns.longClick) {
    cycleSetting(g_settingsUi.selectedIndex);
    drawSettings();
    return;
  }
  if (btns.doubleClick || btns.tripleClick) {
    mode = MODE_LIBRARY;
    drawLibrary();
    return;
  }
}

static void drawBookmarksBookSelect() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int y = drawSectionHeader("Bookmarks", true);

  if (g_library.bookCount == 0) {
    drawMenuBulletRow(y, "No books", true, false, 0, false);
    display.update();
    return;
  }

  if (g_bookmarkUi.bookIndex < 0) g_bookmarkUi.bookIndex = 0;
  if (g_bookmarkUi.bookIndex >= g_library.bookCount) g_bookmarkUi.bookIndex = g_library.bookCount - 1;

  int visible = menuRows(y, lineH, g_library.bookCount);

  int top = g_bookmarkUi.bookIndex - (visible / 2);
  if (top < 0) top = 0;
  if (top > g_library.bookCount - visible) top = max(0, g_library.bookCount - visible);

  for (int i = 0; i < visible; i++) {
    int idx = top + i;
    if (idx >= g_library.bookCount) break;
    drawMenuBulletRow(y, String(g_library.books[idx].name), idx == g_bookmarkUi.bookIndex, idx == g_bookmarkUi.bookIndex, 0, false);
    y += lineH;
  }

  display.update();
}

static void drawBookmarksList() {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap;
  int y = drawSectionHeader("Bookmarks", true);

  String bookPath = String(g_library.books[g_bookmarkUi.bookIndex].path);
  String key = prefKeyForBook(bookPath);
  g_bookmarkUi.count = loadBookmarksForKey(key, g_bookmarkUi.pages, g_bookmarkUi.offsets);
  if (g_bookmarkUi.selectedIndex >= (int)g_bookmarkUi.count) g_bookmarkUi.selectedIndex = max(0, (int)g_bookmarkUi.count - 1);

  if (g_bookmarkUi.count == 0) {
    drawMenuBulletRow(y, "No bookmarks", true, false, 0, false);
    display.update();
    return;
  }

  File f = FS.open(bookPath, "r");
  if (!f) {
    drawMenuBulletRow(y, "Open failed", true, false, 0, false);
    display.update();
    return;
  }

  int visible = menuRows(y, lineH, g_bookmarkUi.count);

  int top = g_bookmarkUi.selectedIndex - (visible / 2);
  if (top < 0) top = 0;
  if (top > (int)g_bookmarkUi.count - visible) top = max(0, (int)g_bookmarkUi.count - visible);

  for (int i = 0; i < visible; i++) {
    int idx = top + i;
    if (idx >= (int)g_bookmarkUi.count) break;

    int targetPage = (int)g_bookmarkUi.pages[idx];
    if (targetPage < 0) targetPage = 0;

    uint32_t pageOff = resolveBookmarkOffset(bookPath, (uint16_t)targetPage, g_bookmarkUi.offsets[idx]);
    String sn = readBookmarkLabelAtOffset(f, pageOff, targetPage);
    drawMenuBulletRow(y, sn, idx == g_bookmarkUi.selectedIndex, idx == g_bookmarkUi.selectedIndex, 0, false);
    y += lineH;
  }

  f.close();
  display.update();
}

// ============================================================================
//  Web UI helpers
// ============================================================================
static String webUiStyle() {
  return String(
    "<style>"
    ":root{--bg:#f3efe7;--card:#fff;--line:#ddd4c7;--line-soft:#ece5d9;--text:#1f2328;--muted:#667085;--link:#3c5a7a;--ok:#216e39;--okbg:#e7f6ec;--warn:#8a5a00;--warnbg:#fff4d6;--danger:#6e2a2a}"
    "*{box-sizing:border-box}"
    "body{margin:0;background:var(--bg);color:var(--text);font:15px/1.45 system-ui,sans-serif}"
    ".wrap{max-width:820px;margin:0 auto;padding:18px}"
    ".wide{max-width:1020px}"
    ".top{display:flex;justify-content:space-between;align-items:flex-start;gap:12px;margin-bottom:14px}"
    ".top a,.link{color:var(--link);text-decoration:none}"
    ".top a:hover,.link:hover{text-decoration:underline}"
    ".muted{color:var(--muted);font-size:13px}"
    ".card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 15px;margin:0 0 14px;box-shadow:0 1px 0 rgba(0,0,0,.03)}"
    ".grid{display:grid;gap:12px}"
    ".actions{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:14px}"
    ".nav{display:flex;flex-wrap:wrap;gap:10px 14px;font-size:14px}"
    ".nav a{color:var(--link);text-decoration:none}"
    ".list{list-style:none;padding:0;margin:0}"
    ".list li{padding:11px 0;border-top:1px solid var(--line-soft)}"
    ".list li:first-child{border-top:0;padding-top:0}"
    ".row{display:flex;justify-content:space-between;gap:12px;align-items:flex-start}"
    ".meta{color:var(--muted);font-size:13px}"
    ".pill{display:inline-block;background:#f6f2ea;color:#6b6358;border-radius:999px;padding:3px 8px;font-size:12px}"
    ".pre{white-space:pre-wrap;line-height:1.45;padding:12px;border:1px solid var(--line);border-radius:10px;background:#fcfaf7}"
    ".danger{background:var(--danger)}"
    ".banner-ok{background:var(--okbg);color:var(--ok);border:1px solid #cfe9d7;border-radius:12px;padding:12px 13px;margin-bottom:14px}"
    ".banner-warn{background:var(--warnbg);color:var(--warn);border:1px solid #ecd9a3;border-radius:12px;padding:12px 13px;margin-bottom:14px}"
    ".stats{display:grid;gap:10px;grid-template-columns:repeat(2,minmax(0,1fr));margin-top:12px}"
    ".stat{padding:11px 12px;border:1px solid var(--line-soft);border-radius:12px;background:#fcfaf7}"
    ".stat b{display:block;font-size:17px;line-height:1.2;margin-top:2px}"
    ".bar{height:10px;border-radius:999px;background:#ece5d9;overflow:hidden;border:1px solid #e0d7ca;margin-top:12px}"
    ".bar > span{display:block;height:100%;background:#3c5a7a}"
    ".stack{display:grid;gap:8px}"
    ".small{font-size:13px}"
    "button,.btn{display:inline-flex;align-items:center;justify-content:center;border:0;border-radius:10px;background:#1f2328;color:#fff;padding:10px 14px;font:600 14px system-ui,sans-serif;text-decoration:none;cursor:pointer}"
    ".btn.secondary{background:#eef2f6;color:#334e68;border:1px solid #d8e0e8}"
    "input[type=text],input[type=file],select{width:100%;box-sizing:border-box;border:1px solid #c9c2b8;border-radius:10px;background:#fff;padding:10px;font:inherit}"
    "h1,h2,h3,p{margin:0}"
    "h1,h2,h3{margin-bottom:6px}"
    "p + p{margin-top:10px}"
    "@media(min-width:760px){.stats{grid-template-columns:repeat(4,minmax(0,1fr))}}"
    "@media(max-width:640px){.row,.top{flex-direction:column}.wrap{padding:14px}}"
    "</style>"
  );
}

static String webPageStart(const String& title, const String& subtitle, const String& navHtml, bool wide = false) {
  String out;
  out.reserve(1100);
  out = "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>";
  out += title;
  out += "</title>";
  out += webUiStyle();
  out += "</head><body><div class='wrap";
  if (wide) out += " wide";
  out += "'><div class='top'><div><h1>";
  out += title;
  out += "</h1><div class='muted'>";
  out += subtitle;
  out += "</div></div>";
  if (navHtml.length() > 0) {
    out += "<div class='nav'>";
    out += navHtml;
    out += "</div>";
  }
  out += "</div>";
  return out;
}

static String webPageEnd() {
  return String("</div></body></html>");
}

static String htmlEscape(const String& in) {
  String out;
  out.reserve(in.length() + 16);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '"') out += "&quot;";
    else if (c == '\'') out += "&#39;";
    else out += c;
  }
  return out;
}

static String humanBytes(size_t bytes) {
  if (bytes < 1024) return String(bytes) + " B";
  if (bytes < (1024UL * 1024UL)) return String(bytes / 1024.0f, 1) + " KB";
  return String(bytes / 1024.0f / 1024.0f, 2) + " MB";
}

static int storageUsedPct() {
  size_t totalBytes = fsTotalBytesSafe();
  size_t usedBytes = fsUsedBytesSafe();
  if (totalBytes == 0) return 0;
  int pct = (int)((usedBytes * 100UL) / totalBytes);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

static String storageCardHtml(const char* title = "Storage") {
  size_t totalBytes = fsTotalBytesSafe();
  size_t usedBytes = fsUsedBytesSafe();
  size_t freeBytes = fsFreeBytesSafe();
  int pct = storageUsedPct();

  String out;
  out.reserve(900);
  out += "<div class='card'><h2>";
  out += title;
  out += "</h2><div class='stats'>";
  out += "<div class='stat'><span class='muted'>Books</span><b>" + String(g_library.bookCount) + "</b></div>";
  out += "<div class='stat'><span class='muted'>Used</span><b>" + humanBytes(usedBytes) + "</b></div>";
  out += "<div class='stat'><span class='muted'>Free</span><b>" + humanBytes(freeBytes) + "</b></div>";
  out += "<div class='stat'><span class='muted'>Total</span><b>" + humanBytes(totalBytes) + "</b></div>";
  out += "</div><div class='bar'><span style='width:" + String(pct) + "%'></span></div>";
  out += "<div class='muted' style='margin-top:8px'>" + String(pct) + "% of internal storage currently used.</div></div>";
  return out;
}

static String successPage(const String& title, const String& subtitle, const String& banner, const String& innerHtml) {
  String out = webPageStart(title, subtitle, "<a href='/'>Home</a><a href='/files'>Files</a><a href='/settings'>Settings</a>");
  out += "<div class='banner-ok'>" + banner + "</div>";
  out += innerHtml;
  out += webPageEnd();
  return out;
}

static uint32_t resolveBookmarkOffset(const String& path, uint16_t page, uint32_t storedOffset) {
  File f = FS.open(path, "r");
  if (!f) return 0;

  size_t size = f.size();
  if (storedOffset != 0xFFFFFFFFUL && storedOffset < size) {
    storeOffsetCache(path, page, storedOffset);
    f.close();
    return storedOffset;
  }

  uint32_t off = pageOffsetForPage(f, path, page);
  f.close();
  return off;
}

static String readPageTextForWeb(const String& path, int page) {
  File f = FS.open(path, "r");
  if (!f) return String("Open failed.");
  uint32_t off = pageOffsetForPage(f, path, page);
  String out;
  out.reserve(900);
  (void)readPageFromFile(f, off, false, &out);
  f.close();
  out.trim();
  if (out.length() == 0) out = "(empty)";
  return out;
}

// ============================================================================
//  Web handlers
// ============================================================================
static void handleRoot() {
  loadBooks();

  size_t totalBytes = FS.totalBytes();
  size_t usedBytes = FS.usedBytes();
  size_t freeBytes = (totalBytes >= usedBytes) ? (totalBytes - usedBytes) : 0;

  String subtitle = "Firmware ";
  subtitle += FW_VERSION;
  subtitle += " &middot; ";
  subtitle += String(g_library.bookCount);
  subtitle += " books &middot; Free: ";
  subtitle += humanBytes(freeBytes);
  subtitle += " / ";
  subtitle += humanBytes(totalBytes);

  String out = webPageStart(
    "Pala One",
    subtitle,
    "<a href='/files'>Files</a><a href='/bookmarks'>Bookmarks</a><a href='/list'>List</a><a href='/settings'>Settings</a><a href='/reset'>Factory reset</a>"
  );

  out += storageCardHtml();

  out +=
    "<div class='card'><h2>Upload book</h2>"
    "<p class='muted'>Send UTF-8 plain text files to <b>/books</b> on the device, then sort them into folders from the Files page.</p>"
    "<form method='POST' action='/upload' enctype='multipart/form-data' accept-charset='UTF-8' style='margin-top:14px'>"
    "<input type='file' name='file' accept='.txt,text/plain' required>"
    "<div class='actions'><button type='submit'>Upload</button><a class='btn secondary' href='/files'>Manage files</a></div>"
    "</form></div>";

  out += "<div class='card'><h2>Notes</h2><p class='muted'>Uploaded books are normalized and compacted before saving, so a source TXT can be larger than the final stored file. The reader is optimized for UTF-8 plain text and Latin-based languages.</p></div>";

  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleFiles() {
  loadBooks();
  String out = webPageStart(
    "Files",
    "Manage books, folders and library structure for Pala One.",
    "<a href='/'>Home</a><a href='/bookmarks'>Bookmarks</a><a href='/settings'>Settings</a>",
    true
  );

  out +=
    "<div class='card'><h2>Create folder</h2>"
    "<form method='POST' action='/mkdir' class='stack' accept-charset='UTF-8' style='margin-top:12px'>"
    "<input type='text' name='folder' placeholder='books or classics/english' maxlength='64'>"
    "<div class='actions'><button type='submit'>Create folder</button><span class='muted'>Folders live inside /books.</span></div>"
    "</form></div>";

  out += "<div class='card'><h2>Folders</h2>";
  if (g_library.folderCount == 0) {
    out += "<p class='muted'>No folders yet. Books currently live in the root of /books.</p>";
  } else {
    out += "<ul class='list'>";
    for (int i = 0; i < g_library.folderCount; i++) {
      out += "<li><div class='row'><div><span class='pill'>";
      out += htmlEscape(prettyRelativeLabel(String(g_library.folders[i])));
      out += "</span></div><div><a class='link' href='/rmdir?folder=";
      out += htmlEscape(g_library.folders[i]);
      out += "' onclick=\"return confirm('Delete folder? Only empty folders can be deleted.')\">Delete</a></div></div></li>";
    }
    out += "</ul>";
  }
  out += "</div>";

  out += "<div class='card'><h2>Library files</h2>";
  if (g_library.bookCount >= MAX_BOOKS) out += "<p style='color:#b91c1c;font-weight:600'>&#9888; Library full (80 books max). Delete books to make room.</p>";
  if (g_library.folderCount >= MAX_FOLDERS) out += "<p style='color:#b91c1c;font-weight:600'>&#9888; Folder limit reached (32 max).</p>";

  if (g_library.bookCount == 0) {
    out += "<p class='muted'>No books uploaded yet.</p>";
  } else {
    out += "<ul class='list'>";
    for (int i = 0; i < g_library.bookCount; i++) {
      String bookPath = String(g_library.books[i].path);
      String folderLabel = g_library.books[i].folder[0] ? prettyRelativeLabel(g_library.books[i].folder) : String("Root");
      int savedPage = savedPageForBookPath(bookPath) + 1;
      if (savedPage < 1) savedPage = 1;

      out += "<li><div class='row'><div><h3>";
      out += htmlEscape(String(g_library.books[i].name));
      out += "</h3><div class='meta'>";
      out += String((int)g_library.books[i].size);
      out += " bytes &middot; folder: ";
      out += htmlEscape(folderLabel);
      out += " &middot; current page: ";
      out += String(savedPage);
      out += "</div>";

      out += "<form method='POST' action='/jumppage' class='stack small' accept-charset='UTF-8' style='margin-top:10px'>";
      out += "<input type='hidden' name='id' value='" + String(i) + "'>";
      out += "<div class='row' style='align-items:end;gap:10px'><div style='flex:1'><input type='text' name='page' value='" + String(savedPage) + "' inputmode='numeric' placeholder='Page'></div><div><button type='submit'>Jump</button></div></div>";
      out += "<div class='muted'>Set the page that should open next on the device.<br><span class='muted'>The first open may take a moment.</span></div></form>";

      out += "<form method='POST' action='/move' class='stack small' accept-charset='UTF-8' style='margin-top:10px'>";
      out += "<input type='hidden' name='id' value='" + String(i) + "'>";
      out += "<input type='text' name='folder' value='" + htmlEscape(String(g_library.books[i].folder)) + "' placeholder='leave blank for root' maxlength='64'>";
      out += "<div class='actions'><button type='submit'>Move</button><span class='muted'>Use the exact folder path.</span></div></form></div><div><a class='link' href='/del?id=" + String(i) + "' onclick=\"return confirm('Delete file?')\">Delete</a></div></div></li>";
    }
    out += "</ul>";
  }

  out += "</div>";
  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleDelete() {
  if (!server.hasArg("id")) {
    server.send(400, "text/plain; charset=utf-8", "missing id");
    return;
  }

  loadBooks();
  int id = server.arg("id").toInt();
  if (id < 0 || id >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad id");
    return;
  }

  String path = String(g_library.books[id].path);
  if (g_reader.currentBookPath == path) {
    clearCurrentBookState();
    resetPreviewState();
    syncWakeState(false);
  }

  if (FS.exists(path)) FS.remove(path);
  deleteBookMetadata(path);
  resetOffsetCache();

  server.sendHeader("Location", "/files");
  server.send(302, "text/plain", "");
}

static void handleCreateFolder() {
  ensureBooksDir();
  if (!server.hasArg("folder")) {
    server.send(400, "text/plain; charset=utf-8", "missing folder");
    return;
  }

  loadBooks();
  String folder = sanitizeFolderInput(server.arg("folder"));
  if (folder.length() == 0) {
    server.send(400, "text/plain; charset=utf-8", "bad folder");
    return;
  }
  if (g_library.folderCount >= MAX_FOLDERS) {
    server.send(409, "text/plain; charset=utf-8", "folder limit reached");
    return;
  }

  String fullPath = "/books/" + folder;
  if (!ensureDirRecursive(fullPath)) {
    server.send(500, "text/plain; charset=utf-8", "mkdir failed");
    return;
  }

  server.sendHeader("Location", "/files");
  server.send(302, "text/plain", "");
}

static void handleDeleteFolder() {
  if (!server.hasArg("folder")) {
    server.send(400, "text/plain; charset=utf-8", "missing folder");
    return;
  }

  String folder = sanitizeFolderInput(server.arg("folder"));
  if (folder.length() == 0) {
    server.send(400, "text/plain; charset=utf-8", "bad folder");
    return;
  }

  String fullPath = "/books/" + folder;
  if (!FS.exists(fullPath)) {
    server.send(404, "text/plain; charset=utf-8", "folder not found");
    return;
  }
  if (!isDirEmpty(fullPath)) {
    server.send(409, "text/plain; charset=utf-8", "folder not empty");
    return;
  }
  if (!FS.rmdir(fullPath)) {
    server.send(500, "text/plain; charset=utf-8", "delete failed");
    return;
  }

  server.sendHeader("Location", "/files");
  server.send(302, "text/plain", "");
}

static void handleMoveBook() {
  loadBooks();
  if (!server.hasArg("id")) {
    server.send(400, "text/plain; charset=utf-8", "missing id");
    return;
  }

  int id = server.arg("id").toInt();
  if (id < 0 || id >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad id");
    return;
  }

  String oldPath = String(g_library.books[id].path);
  String folder = sanitizeFolderInput(server.arg("folder"));
  String destDir = (folder.length() == 0) ? String("/books") : String("/books/") + folder;

  if (!ensureDirRecursive(destDir)) {
    server.send(500, "text/plain; charset=utf-8", "folder create failed");
    return;
  }

  String newPath = destDir + "/" + lastPathComponent(oldPath);
  if (newPath == oldPath) {
    server.sendHeader("Location", "/files");
    server.send(302, "text/plain", "");
    return;
  }
  if (FS.exists(newPath)) {
    server.send(409, "text/plain; charset=utf-8", "destination exists");
    return;
  }

  bool wasCurrent = (g_reader.currentBookPath == oldPath);
  if (wasCurrent && g_reader.file) g_reader.file.close();

  if (!FS.rename(oldPath, newPath)) {
    server.send(500, "text/plain; charset=utf-8", "move failed");
    return;
  }

  migrateBookMetadata(oldPath, newPath);
  resetOffsetCache();
  if (wasCurrent) g_reader.file = FS.open(newPath, "r");

  server.sendHeader("Location", "/files");
  server.send(302, "text/plain", "");
}

static void handleJumpPageWeb() {
  loadBooks();
  if (!server.hasArg("id") || !server.hasArg("page")) {
    server.send(400, "text/plain; charset=utf-8", "missing id/page");
    return;
  }

  int id = server.arg("id").toInt();
  if (id < 0 || id >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad id");
    return;
  }

  int page = server.arg("page").toInt();
  if (page < 1) page = 1;
  int zeroBasedPage = page - 1;

  String path = String(g_library.books[id].path);
  String key = prefKeyForBook(path);
  prefs.putInt((key + "_p").c_str(), zeroBasedPage);

  if (g_reader.currentBookPath == path) {
    g_reader.pageIndex = zeroBasedPage;
    if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
    resetSaveThrottle();
    saveProgressThrottled(true);
    savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
  }

  server.sendHeader("Location", "/files");
  server.send(302, "text/plain", "");
}

static void handleUploadDone() {
  if (!g_upload.bookOk) {
    server.send(400, "text/plain; charset=utf-8", g_upload.bookError.length() ? g_upload.bookError : "Upload failed");
    return;
  }

  loadBooks();
  size_t totalBytes = FS.totalBytes();
  size_t usedBytes = FS.usedBytes();
  size_t freeBytes = (totalBytes >= usedBytes) ? (totalBytes - usedBytes) : 0;

  String finalPath = "/books/" + g_upload.bookFinalName;
  size_t storedSize = 0;
  File stored = FS.open(finalPath, "r");
  if (stored) {
    storedSize = stored.size();
    stored.close();
  }

  String inner;
  inner.reserve(1200);
  inner += "<div class='card'><h2>Upload complete</h2><p class='muted'>Your book is now stored on the device and available in the library.</p>";
  inner += "<div class='stats'>";
  inner += "<div class='stat'><span class='muted'>Book</span><b>" + htmlEscape(g_upload.bookFinalName) + "</b></div>";
  inner += "<div class='stat'><span class='muted'>Stored size</span><b>" + humanBytes(storedSize) + "</b></div>";
  inner += "<div class='stat'><span class='muted'>Books now</span><b>" + String(g_library.bookCount) + "</b></div>";
  inner += "<div class='stat'><span class='muted'>Free space</span><b>" + humanBytes(freeBytes) + "</b></div>";
  inner += "</div><div class='actions'><a class='btn' href='/'>Upload another</a><a class='btn secondary' href='/files'>Open files</a></div></div>";
  inner += storageCardHtml();

  String page = successPage(
    "Upload complete",
    "Book saved successfully.",
    "&#10003; Upload finished. No more blank status page.",
    inner
  );
  server.send(200, "text/html; charset=utf-8", page);
}

static void handleBookmarksWeb() {
  loadBooks();
  String out = webPageStart(
    "Bookmarks",
    "Saved reading positions for Pala One, grouped by book.",
    "<a href='/'>Home</a><a href='/files'>Files</a><a href='/settings'>Settings</a>",
    true
  );

  if (g_library.bookCount == 0) out += "<div class='card'><p class='muted'>No books available yet.</p></div>";

  for (int i = 0; i < g_library.bookCount; i++) {
    String bookPath = String(g_library.books[i].path);
    String key = prefKeyForBook(bookPath);
    uint16_t pages[MAX_BOOKMARKS];
    uint32_t offsets[MAX_BOOKMARKS];
    uint8_t count = loadBookmarksForKey(key, pages, offsets);

    out += "<div class='card'><h2>";
    out += htmlEscape(String(g_library.books[i].name));
    out += "</h2>";

    if (count == 0) {
      out += "<p class='muted'>No bookmarks</p></div>";
      continue;
    }

    File f = FS.open(bookPath, "r");
    if (!f) {
      out += "<p class='muted'>Open failed</p></div>";
      continue;
    }

    out += "<ul class='list'>";

    for (int j = 0; j < count; j++) {
      int targetPage = (int)pages[j];
      if (targetPage < 0) targetPage = 0;

      uint32_t pageOff = resolveBookmarkOffset(bookPath, (uint16_t)targetPage, offsets[j]);
      String sn = readBookmarkLabelAtOffset(f, pageOff, targetPage);
      out += "<li><div class='row'><div><div class='pill'>Bookmark ";
      out += String(j + 1);
      out += "</div><p class='meta' style='margin-top:8px'>";
      out += htmlEscape(sn);
      out += "</p></div><div><a class='link' href='/viewbm?book=" + String(i) + "&idx=" + String(j) + "'>View</a> | ";
      out += "<a class='link' href='/delbm?book=" + String(i) + "&idx=" + String(j) + "' onclick=\"return confirm('Delete bookmark?')\">Delete</a></div></div></li>";
    }

    out += "</ul><div class='actions'><a class='btn secondary' href='/exportbm?book=" + String(i) + "'>Download all bookmarks</a></div></div>";
    f.close();
  }

  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleDeleteBookmarkWeb() {
  if (!server.hasArg("book") || !server.hasArg("idx")) {
    server.send(400, "text/plain; charset=utf-8", "missing book/idx");
    return;
  }

  loadBooks();
  int b = server.arg("book").toInt();
  int idx = server.arg("idx").toInt();
  if (b < 0 || b >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad book");
    return;
  }

  String key = prefKeyForBook(String(g_library.books[b].path));
  uint16_t pages[MAX_BOOKMARKS];
  uint32_t offsets[MAX_BOOKMARKS];
  uint8_t count = loadBookmarksForKey(key, pages, offsets);
  if (idx < 0 || idx >= count) {
    server.send(400, "text/plain; charset=utf-8", "bad idx");
    return;
  }

  for (int i = idx + 1; i < count; i++) {
    pages[i - 1] = pages[i];
    offsets[i - 1] = offsets[i];
  }
  count--;
  saveBookmarksForKey(key, pages, offsets, count);

  server.sendHeader("Location", "/bookmarks");
  server.send(302, "text/plain", "");
}

static void handleViewBookmarkWeb() {
  if (!server.hasArg("book") || !server.hasArg("idx")) {
    server.send(400, "text/plain; charset=utf-8", "missing book/idx");
    return;
  }

  loadBooks();
  int b = server.arg("book").toInt();
  int idx = server.arg("idx").toInt();
  if (b < 0 || b >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad book");
    return;
  }

  String key = prefKeyForBook(String(g_library.books[b].path));
  uint16_t pages[MAX_BOOKMARKS];
  uint32_t offsets[MAX_BOOKMARKS];
  uint8_t count = loadBookmarksForKey(key, pages, offsets);
  if (idx < 0 || idx >= count) {
    server.send(400, "text/plain; charset=utf-8", "bad idx");
    return;
  }

  int page = (int)pages[idx];
  String bookPath = String(g_library.books[b].path);
  File vf = FS.open(bookPath, "r");
  String txt;
  if (!vf) {
    txt = "Open failed.";
  } else {
    uint32_t off = resolveBookmarkOffset(bookPath, (uint16_t)page, offsets[idx]);
    txt.reserve(900);
    (void)readPageFromFile(vf, off, false, &txt);
    vf.close();
    txt.trim();
    if (txt.length() == 0) txt = "(empty)";
  }
  String out = webPageStart(
    "Bookmark View",
    "Preview the saved page text for this bookmark.",
    "<a href='/bookmarks'>&#8592; Back</a><a href='/files'>Files</a><a href='/'>Home</a>",
    true
  );

  out += "<div class='card'><h2>";
  out += htmlEscape(String(g_library.books[b].name));
  out += "</h2><p class='muted'>Bookmark ";
  out += String(idx + 1);
  out += "</p><pre class='pre'>";
  out += htmlEscape(txt);
  out += "</pre><div class='actions'><a class='btn secondary' href='/exportbm?book=" + String(b) + "'>Download all bookmarks</a></div></div>";
  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleExportBookmarksWeb() {
  if (!server.hasArg("book")) {
    server.send(400, "text/plain; charset=utf-8", "missing book");
    return;
  }

  loadBooks();
  int b = server.arg("book").toInt();
  if (b < 0 || b >= g_library.bookCount) {
    server.send(400, "text/plain; charset=utf-8", "bad book");
    return;
  }

  String bookPath = String(g_library.books[b].path);
  String key = prefKeyForBook(bookPath);
  uint16_t pages[MAX_BOOKMARKS];
  uint32_t offsets[MAX_BOOKMARKS];
  uint8_t count = loadBookmarksForKey(key, pages, offsets);

  if (count == 0) {
    server.send(404, "text/plain; charset=utf-8", "No bookmarks for this book");
    return;
  }

  File f = FS.open(bookPath, "r");
  if (!f) {
    server.send(500, "text/plain; charset=utf-8", "Open failed");
    return;
  }

  String exportName = stripTxtExt(lastPathComponent(bookPath));
  exportName.replace(' ', '_');
  exportName += "_bookmarks.txt";

  String out;
  out.reserve(8192);

  out += "Book: ";
  out += stripTxtExt(lastPathComponent(bookPath));
  out += "\n";

  out += "Bookmarks: ";
  out += String(count);
  out += "\n\n";

  for (int i = 0; i < count; i++) {
    int targetPage = (int)pages[i];
    if (targetPage < 0) targetPage = 0;

    uint32_t pageOff = resolveBookmarkOffset(bookPath, (uint16_t)targetPage, offsets[i]);
    String label = readBookmarkLabelAtOffset(f, pageOff, targetPage);
    String txt = readPageTextForWeb(bookPath, targetPage);

    out += "==================================================\n";
    out += "Bookmark ";
    out += String(i + 1);
    out += "\n";
    out += label;
    out += "\n";
    out += "--------------------------------------------------\n";
    out += txt;
    out += "\n\n";
  }

  f.close();

  server.sendHeader(
    "Content-Disposition",
    String("attachment; filename=\"") + exportName + "\""
  );
  server.send(200, "text/plain; charset=utf-8", out);
}

static void doFactoryReset() {
  safeCloseCurrentBook();
  clearCurrentBookState();
  resetUiEphemeralState();
  resetNavigationState();
  syncWakeState(false);

  prefs.clear();
  g_pig = PigGame();
  g_planet.head = PlanetHeader();
  g_planet.extra = PlanetExtra();
  FS.end();
  delay(100);
  FS.format();
  delay(200);
  if (!FS.begin(true)) return;
  ensureBooksDir();
  resetOffsetCache();
  loadBooks();
}

static void handleResetConfirm() {
  String out = webPageStart(
    "Factory Reset",
    "Erase all books, bookmarks, progress, and custom assets.",
    "<a href='/'>Back</a>"
  );
  out +=
    "<div class='card'><h2>Confirm reset</h2>"
    "<p><strong>This will delete ALL books, bookmarks and reading progress.</strong></p>"
    "<p class='muted'>The device filesystem will be formatted and settings will return to defaults.</p>"
    "<form method='POST' action='/reset' style='margin-top:14px'><button class='danger' type='submit'>Yes, reset</button></form>"
    "</div>";
  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleResetDo() {
  doFactoryReset();

  String inner;
  inner.reserve(600);
  inner += "<div class='card'><h2>Factory reset complete</h2><p class='muted'>All books, bookmarks, progress and custom assets were removed. The device is now back to a clean state.</p><div class='actions'><a class='btn' href='/'>Go to home</a><a class='btn secondary' href='/files'>Open files</a></div></div>";
  inner += storageCardHtml();

  String page = successPage(
    "Reset complete",
    "Pala One was reset successfully.",
    "&#10003; Factory reset complete.",
    inner
  );
  server.send(200, "text/html; charset=utf-8", page);
}

static void handleListWeb() {
  loadListItems();
  String out = webPageStart(
    "List",
    "Create a simple shopping or to-do list for Pala One.",
    "<a href='/'>Home</a><a href='/files'>Files</a><a href='/bookmarks'>Bookmarks</a><a href='/settings'>Settings</a>",
    true
  );

  out += "<div class='card'><h2>Edit list</h2><p class='muted'>Items appear on the device only when at least one line contains text. Hold the button on the device to mark an item as done.</p>";
  out += "<form method='POST' action='/list' class='stack' accept-charset='UTF-8' style='margin-top:12px'>";
  for (int i = 0; i < MAX_LIST_ITEMS; i++) {
    String value = (i < g_list.count) ? htmlEscape(String(g_list.items[i].text)) : String("");
    String checked = (i < g_list.count && g_list.items[i].done) ? " checked" : "";
    out += "<div class='row' style='align-items:center;gap:10px'><div style='width:26px;text-align:center'><input type='checkbox' name='done" + String(i) + "' value='1'" + checked + "></div><div style='flex:1'><input type='text' name='item" + String(i) + "' value='" + value + "' maxlength='64' placeholder='List item'></div></div>";
  }
  out += "<div class='actions'><button type='submit'>Save list</button><button type='submit' formaction='/list-clear-done'>Delete checked items</button><span class='muted'>Blank rows are ignored. Checked rows can be removed directly.</span></div></form></div>";
  out += webPageEnd();
  server.send(200, "text/html; charset=utf-8", out);
}

static void handleListSaveWeb() {
  ListState newList;
  newList.count = 0;
  newList.selectedIndex = 0;

  for (int i = 0; i < MAX_LIST_ITEMS; i++) {
    String name = String("item") + String(i);
    String doneName = String("done") + String(i);
    String text = server.arg(name);
    sanitizeListText(text);
    if (text.length() == 0) continue;
    strncpy(newList.items[newList.count].text, text.c_str(), MAX_LIST_TEXT);
    newList.items[newList.count].text[MAX_LIST_TEXT] = '\0';
    newList.items[newList.count].done = server.hasArg(doneName) ? 1 : 0;
    newList.count++;
    if (newList.count >= MAX_LIST_ITEMS) break;
  }

  g_list = newList;
  saveListItems();
  if (!listHasVisibleItems() && mode == MODE_LIST) {
    mode = MODE_LIBRARY;
  }
  server.sendHeader("Location", "/list");
  server.send(302, "text/plain", "");
}

static void handleListClearDoneWeb() {
  ListState newList;
  newList.count = 0;
  newList.selectedIndex = 0;

  for (int i = 0; i < MAX_LIST_ITEMS; i++) {
    String name = String("item") + String(i);
    String doneName = String("done") + String(i);
    String text = server.arg(name);
    sanitizeListText(text);

    if (text.length() == 0) continue;
    if (server.hasArg(doneName)) continue;  // checked in web UI => delete it

    strncpy(newList.items[newList.count].text, text.c_str(), MAX_LIST_TEXT);
    newList.items[newList.count].text[MAX_LIST_TEXT] = '\0';
    newList.items[newList.count].done = 0;
    newList.count++;
    if (newList.count >= MAX_LIST_ITEMS) break;
  }

  g_list = newList;
  saveListItems();
  if (!listHasVisibleItems() && mode == MODE_LIST) mode = MODE_LIBRARY;

  server.sendHeader("Location", "/list");
  server.send(302, "text/plain", "");
}

static void handleSettings() {
  String sel8 = (g_settings.fontSize == 8) ? " selected" : "";
  String sel10 = (g_settings.fontSize == 10) ? " selected" : "";
  String sel12 = (g_settings.fontSize == 12) ? " selected" : "";
  String sel14 = (g_settings.fontSize == 14) ? " selected" : "";

  String ss30 = (g_settings.sleepSecs == 30) ? " selected" : "";
  String ss60 = (g_settings.sleepSecs == 60) ? " selected" : "";
  String ss120 = (g_settings.sleepSecs == 120) ? " selected" : "";
  String ss300 = (g_settings.sleepSecs == 300) ? " selected" : "";
  String ss600 = (g_settings.sleepSecs == 600) ? " selected" : "";
  String ss1800 = (g_settings.sleepSecs == 1800) ? " selected" : "";

  String lg0 = (g_settings.lineGap == 0) ? " selected" : "";
  String lg1 = (g_settings.lineGap == 1) ? " selected" : "";
  String lg2 = (g_settings.lineGap == 2) ? " selected" : "";
  String lg3 = (g_settings.lineGap == 3) ? " selected" : "";

  bool hasSleepImg = FS.exists("/sleep.bin");

  String out;
  out.reserve(4800);
  out =
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Settings</title>"
    "<style>"
    "body{margin:0;background:#f3efe7;color:#1f2328;font:15px/1.45 system-ui,sans-serif}"
    ".wrap{max-width:760px;margin:0 auto;padding:18px}"
    ".top{display:flex;justify-content:space-between;align-items:center;gap:12px;margin-bottom:14px}"
    ".top a,.link{color:#3c5a7a;text-decoration:none}"
    ".muted{color:#667085;font-size:13px}"
    ".card{background:#fff;border:1px solid #ddd4c7;border-radius:14px;padding:14px 15px;margin:0 0 14px;box-shadow:0 1px 0 rgba(0,0,0,.03)}"
    ".grid{display:grid;gap:12px}"
    "label{display:block;font-weight:600;margin:0 0 6px}"
    "select,input[type=file]{width:100%;box-sizing:border-box;border:1px solid #c9c2b8;border-radius:10px;background:#fff;padding:10px;font:inherit}"
    ".hint{margin:6px 0 0;color:#667085;font-size:12px}"
    ".actions{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:14px}"
    "button{border:0;border-radius:10px;background:#1f2328;color:#fff;padding:10px 14px;font:600 14px system-ui,sans-serif}"
    ".status{padding:10px 12px;border-radius:10px;font-size:14px;margin:10px 0 0}"
    ".ok{background:#e7f6ec;color:#216e39}"
    ".idle{background:#f6f2ea;color:#6b6358}"
    "h1,h2{margin:0 0 6px}"
    "p{margin:0 0 10px}"
    "@media(min-width:620px){.grid.cols-2{grid-template-columns:1fr 1fr}}"
    "</style></head><body><div class='wrap'>"
    "<div class='top'><div><h1>Pala One Settings</h1><div class='muted'>Firmware " FW_VERSION " configuration page stored directly on the device.</div></div><a href='/'>&#8592; Home</a></div>"
    "<div class='card'><h2>Reading</h2><form method='POST' action='/settings' accept-charset='UTF-8'><div class='grid cols-2'><div><label for='font'>Font size</label><select id='font' name='font'>"
    "<option value='8'"; out += sel8; out += ">8px &mdash; tiny</option>";
  out += "<option value='10'"; out += sel10; out += ">10px &mdash; small</option>";
  out += "<option value='12'"; out += sel12; out += ">12px &mdash; medium</option>";
  out += "<option value='14'"; out += sel14; out += ">14px &mdash; large</option>";
  out +=
    "</select><div class='hint'>Controls how many lines fit on each page.</div></div>"
    "<div><label for='sleep'>Sleep after</label><select id='sleep' name='sleep'>"
    "<option value='30'"; out += ss30; out += ">30 seconds</option>";
  out += "<option value='60'"; out += ss60; out += ">1 minute</option>";
  out += "<option value='120'"; out += ss120; out += ">2 minutes</option>";
  out += "<option value='300'"; out += ss300; out += ">5 minutes</option>";
  out += "<option value='600'"; out += ss600; out += ">10 minutes</option>";
  out += "<option value='1800'"; out += ss1800; out += ">30 minutes</option>";
  out += "</select><div class='hint'>Auto-sleep keeps battery draw low while idle.</div></div>";
  out += "<div><label for='lgap'>Line spacing</label><select id='lgap' name='lgap'>";
  out += "<option value='0'"; out += lg0; out += ">0 px &mdash; compact</option>";
  out += "<option value='1'"; out += lg1; out += ">1 px &mdash; normal</option>";
  out += "<option value='2'"; out += lg2; out += ">2 px &mdash; relaxed</option>";
  out += "<option value='3'"; out += lg3; out += ">3 px &mdash; loose</option>";
  out +=
    "</select><div class='hint'>A small change here can make text much easier to scan.</div></div>"
    "</div>"
    "<div class='actions' style='margin-top:24px;'><button type='submit'>Save settings</button><span class='muted'>No extra files, scripts, or fonts.</span></div></form></div>"
    "<div class='card'><h2>Screensaver</h2>"
    "<p>Upload raw XBM bytes: <b>3904 bytes</b>, 250&times;122 px, 1-bit, LSB-first, 32 bytes per row.</p>"
    "<p class='muted'>Tip: use <a class='link' href='https://javl.github.io/image2cpp/' target='_blank'>image2cpp</a> with <b>Plain bytes</b>. Invert colors if needed.</p>";

  if (hasSleepImg) {
    out += "<div class='status ok'>&#10003; Custom screensaver active. <a class='link' href='/del-sleep' onclick=\"return confirm('Delete custom screensaver?')\">Delete</a></div>";
  } else {
    out += "<div class='status idle'>Using built-in screensaver.</div>";
  }

  out +=
    "<form method='POST' action='/upload-sleep' enctype='multipart/form-data' style='margin-top:14px'>"
    "<div class='grid'><div><label for='file'>Sleep image file</label><input id='file' type='file' name='file' accept='.bin'></div></div>"
    "<div class='actions'><button type='submit'>Upload image</button></div>"
    "</form></div></div></body></html>";

  server.send(200, "text/html; charset=utf-8", out);
}

static void handleSettingsPost() {
  if (server.hasArg("font")) {
    int fs = server.arg("font").toInt();
    if (fs != 8 && fs != 10 && fs != 12 && fs != 14) fs = 10;
    applyFontSize(fs);
    prefs.putInt("cfg_font", fs);
  }
  if (server.hasArg("sleep")) {
    int ss = server.arg("sleep").toInt();
    if (ss < 10) ss = 10;
    if (ss > 3600) ss = 3600;
    g_settings.sleepSecs = (uint32_t)ss;
    prefs.putInt("cfg_sleep", ss);
  }
  if (server.hasArg("lgap")) {
    int lg = server.arg("lgap").toInt();
    if (lg < 0) lg = 0;
    if (lg > 4) lg = 4;
    g_settings.lineGap = lg;
    prefs.putInt("cfg_lgap", lg);
    invalidateMetrics();
  }
  server.sendHeader("Location", "/settings");
  server.send(302, "text/plain", "");
}

static void handleDeleteSleepImg() {
  if (FS.exists("/sleep.bin")) FS.remove("/sleep.bin");
  server.sendHeader("Location", "/settings");
  server.send(302, "text/plain", "");
}

static void handleUploadSleepDone() {
  if (!g_upload.sleepOk) {
    server.send(400, "text/plain; charset=utf-8", g_upload.sleepError.length() ? g_upload.sleepError : "Sleep image upload failed");
    return;
  }

  String inner;
  inner.reserve(500);
  inner += "<div class='card'><h2>Screensaver updated</h2><p class='muted'>Your custom sleep image was saved successfully and will be shown the next time the device goes to sleep.</p><div class='actions'><a class='btn' href='/settings'>Back to settings</a><a class='btn secondary' href='/'>Home</a></div></div>";

  String page = successPage(
    "Upload complete",
    "Screensaver saved successfully.",
    "&#10003; Custom sleep image uploaded.",
    inner
  );
  server.send(200, "text/html; charset=utf-8", page);
}

// ============================================================================
//  Upload stream handlers
// ============================================================================
static void handleUploadBookStream() {
  HTTPUpload& up = server.upload();

  if (up.status == UPLOAD_FILE_START) {
    g_upload.bookOk = false;
    g_upload.bookError = "";
    g_upload.bookFinalName = "";
    g_upload.bookPendingUtf8Tail = "";
    g_upload.bookTmpPath = "";
    g_webCompactor.reset();

    loadBooks();
    if (g_library.bookCount >= MAX_BOOKS) {
      g_upload.bookError = "Library full";
      return;
    }

    size_t freeBytes = fsFreeBytesSafe();
    if (freeBytes < 8192) {
      g_upload.bookError = "Not enough free space";
      return;
    }

    String clean = sanitizeUploadedFilename(up.filename);
    g_upload.bookFinalName = clean;
    g_upload.bookTmpPath = "/books/" + clean + ".tmp";

    if (FS.exists(g_upload.bookTmpPath)) FS.remove(g_upload.bookTmpPath);
    g_upload.bookTmpFile = FS.open(g_upload.bookTmpPath, "w");
    if (!g_upload.bookTmpFile) {
      g_upload.bookError = "Cannot create temp upload file";
      g_upload.bookTmpPath = "";
    }
  }
  else if (up.status == UPLOAD_FILE_WRITE) {
    if (g_upload.bookTmpFile && up.currentSize > 0) {
      String chunk = g_upload.bookPendingUtf8Tail + String((const char*)up.buf, up.currentSize);
      int cut = utf8CompletePrefixLen(chunk);
      g_upload.bookPendingUtf8Tail = chunk.substring(cut);
      chunk = chunk.substring(0, cut);
      if (chunk.length() > 0) {
        g_upload.bookTmpFile.print(g_webCompactor.feed(normalizeTypography(chunk)));
      }
    }
  }
  else if (up.status == UPLOAD_FILE_END) {
    if (g_upload.bookTmpFile) {
      if (g_upload.bookPendingUtf8Tail.length() > 0) {
        g_upload.bookTmpFile.print(g_webCompactor.feed(normalizeTypography(g_upload.bookPendingUtf8Tail)));
        g_upload.bookPendingUtf8Tail = "";
      }
      g_upload.bookTmpFile.close();

      if (g_upload.bookTmpPath.length() > 0 && up.totalSize > 0) {
        String finalPath = g_upload.bookTmpPath.substring(0, g_upload.bookTmpPath.length() - 4);
        if (FS.exists(finalPath)) {
          FS.remove(finalPath);
          String chapPath = chapterCachePathForBook(finalPath);
          if (FS.exists(chapPath)) FS.remove(chapPath);
        }
        if (FS.rename(g_upload.bookTmpPath, finalPath)) {
          g_upload.bookOk = true;
        } else {
          if (FS.exists(g_upload.bookTmpPath)) FS.remove(g_upload.bookTmpPath);
          g_upload.bookError = "Failed to finalize upload";
        }
      } else {
        if (g_upload.bookTmpPath.length() > 0 && FS.exists(g_upload.bookTmpPath)) FS.remove(g_upload.bookTmpPath);
        g_upload.bookError = "Empty upload";
      }
      g_upload.bookTmpPath = "";
    } else {
      if (g_upload.bookTmpPath.length() > 0 && FS.exists(g_upload.bookTmpPath)) FS.remove(g_upload.bookTmpPath);
      if (g_upload.bookError.length() == 0) g_upload.bookError = "Upload failed";
      g_upload.bookTmpPath = "";
    }
  }
  else if (up.status == UPLOAD_FILE_ABORTED) {
    if (g_upload.bookTmpFile) g_upload.bookTmpFile.close();
    if (g_upload.bookTmpPath.length() > 0 && FS.exists(g_upload.bookTmpPath)) FS.remove(g_upload.bookTmpPath);
    g_upload.bookPendingUtf8Tail = "";
    g_upload.bookTmpPath = "";
    g_upload.bookOk = false;
    g_upload.bookError = "Upload aborted";
  }
}

static void handleUploadSleepStream() {
  HTTPUpload& upS = server.upload();

  if (upS.status == UPLOAD_FILE_START) {
    g_upload.sleepOk = false;
    g_upload.sleepError = "";
    g_upload.sleepTmpPath = "/sleep.bin.tmp";
    if (FS.exists(g_upload.sleepTmpPath)) FS.remove(g_upload.sleepTmpPath);
    g_upload.sleepTmpFile = FS.open(g_upload.sleepTmpPath, "w");
    if (!g_upload.sleepTmpFile) g_upload.sleepError = "Cannot create temp sleep file";
  }
  else if (upS.status == UPLOAD_FILE_WRITE) {
    if (g_upload.sleepTmpFile) g_upload.sleepTmpFile.write(upS.buf, upS.currentSize);
  }
  else if (upS.status == UPLOAD_FILE_END) {
    if (g_upload.sleepTmpFile) g_upload.sleepTmpFile.close();
    File f = FS.open(g_upload.sleepTmpPath, "r");
    size_t sz = f ? f.size() : 0;
    if (f) f.close();

    if (sz != 3904) {
      if (FS.exists(g_upload.sleepTmpPath)) FS.remove(g_upload.sleepTmpPath);
      g_upload.sleepError = "Sleep image must be exactly 3904 bytes";
      g_upload.sleepOk = false;
    } else {
      if (FS.exists("/sleep.bin")) FS.remove("/sleep.bin");
      if (FS.rename(g_upload.sleepTmpPath, "/sleep.bin")) g_upload.sleepOk = true;
      else {
        if (FS.exists(g_upload.sleepTmpPath)) FS.remove(g_upload.sleepTmpPath);
        g_upload.sleepError = "Failed to save sleep image";
      }
    }
    g_upload.sleepTmpPath = "";
  }
  else if (upS.status == UPLOAD_FILE_ABORTED) {
    if (g_upload.sleepTmpFile) g_upload.sleepTmpFile.close();
    if (g_upload.sleepTmpPath.length() > 0 && FS.exists(g_upload.sleepTmpPath)) FS.remove(g_upload.sleepTmpPath);
    g_upload.sleepError = "Sleep image upload aborted";
    g_upload.sleepOk = false;
    g_upload.sleepTmpPath = "";
  }
}

// ============================================================================
//  Upload mode / server lifecycle
// ============================================================================
static void registerWebRoutes() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/files", HTTP_GET, handleFiles);
  server.on("/del", HTTP_GET, handleDelete);
  server.on("/mkdir", HTTP_POST, handleCreateFolder);
  server.on("/move", HTTP_POST, handleMoveBook);
  server.on("/jumppage", HTTP_POST, handleJumpPageWeb);
  server.on("/list", HTTP_GET, handleListWeb);
  server.on("/list", HTTP_POST, handleListSaveWeb);
  server.on("/list-clear-done", HTTP_POST, handleListClearDoneWeb);
  server.on("/rmdir", HTTP_GET, handleDeleteFolder);

  server.on("/reset", HTTP_GET, handleResetConfirm);
  server.on("/reset", HTTP_POST, handleResetDo);

  server.on("/bookmarks", HTTP_GET, handleBookmarksWeb);
  server.on("/delbm", HTTP_GET, handleDeleteBookmarkWeb);
  server.on("/viewbm", HTTP_GET, handleViewBookmarkWeb);
  server.on("/exportbm", HTTP_GET, handleExportBookmarksWeb);

  server.on("/settings", HTTP_GET, handleSettings);
  server.on("/settings", HTTP_POST, handleSettingsPost);
  server.on("/del-sleep", HTTP_GET, handleDeleteSleepImg);

  server.on("/upload-sleep", HTTP_POST, handleUploadSleepDone, handleUploadSleepStream);
  server.on("/upload", HTTP_POST, handleUploadDone, handleUploadBookStream);
}

static void startUploadMode() {
  mode = MODE_UPLOAD;
  g_upload.startedMs = millis();

  prepareMenuFrame();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  IPAddress ip = WiFi.softAPIP();
  String url = String("http://") + ip.toString();

  int y = drawSectionHeader("Upload", true);

  u8g2.setFont(BOLD_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Wi-Fi");
  y += 14;

  u8g2.setFont(MAIN_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print(AP_SSID);
  y += 16;

  u8g2.setFont(BOLD_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Password");
  y += 14;

  u8g2.setFont(MAIN_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print(AP_PASS);
  y += 16;

  u8g2.setFont(BOLD_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Open");
  y += 14;

  u8g2.setFont(MAIN_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print(url.c_str());
  y += 18;

  display.update();
  server.begin();
}

static void stopUploadModeToLibrary() {
  server.stop();

  if (g_upload.bookTmpFile) g_upload.bookTmpFile.close();
  if (g_upload.sleepTmpFile) g_upload.sleepTmpFile.close();

  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);
  delay(100);
  esp_wifi_stop();
  btStop();

  g_upload.bookPendingUtf8Tail = "";
  g_upload.bookTmpPath = "";
  g_upload.bookOk = false;
  g_upload.bookError = "";
  g_upload.bookFinalName = "";

  g_upload.sleepOk = false;
  g_upload.sleepError = "";
  g_upload.sleepTmpPath = "";

  loadBooks();
  mode = MODE_LIBRARY;
  resetInputFrontend();
  drawLibrary();
}

// ============================================================================
//  Serial (USB) upload
// ============================================================================
static void restoreScreenAfterUpload() {
  if (g_serUp.screenShown) {
    g_serUp.screenShown = false;
    if (mode == MODE_READER) renderCurrentPage();
    else if (mode == MODE_BUILD) drawBuild();
    else drawLibrary();
  }
}

static void abortSerialUpload(const String& msg) {
  if (g_serUp.tmpFile) g_serUp.tmpFile.close();
  if (g_serUp.tmpPath.length() > 0 && FS.exists(g_serUp.tmpPath)) FS.remove(g_serUp.tmpPath);
  g_serUp.tmpFile = File();
  g_serUp.tmpPath = "";
  g_serUp.pendingUtf8Tail = "";
  g_serUp.lineBuf = "";
  g_serUp.finalName = "";
  g_serUp.phase = SERUP_IDLE;
  Serial.print("PALA:ERR:");
  Serial.println(msg);
  Serial.flush();
  restoreScreenAfterUpload();
  g_serUp.fastMs = millis();
}

static void redrawLibraryIfVisible() {
  if (mode == MODE_LIBRARY) drawLibrary();
}

// ----------------------------------------------------------------------------
//  Choice dialog (one-button UI)
//  - short click : move selection
//  - double click: confirm the selected option
//  - long/triple click or timeout: cancel
//  The safe option (index 1) is preselected.
// ----------------------------------------------------------------------------
static void drawChoiceDialog(const char* title, const String& item, const char* hint,
                             const char* optAction, const char* optSafe, int selected) {
  prepareMenuFrame();
  int y = drawSectionHeader(title, true);

  u8g2.setFont(BOLD_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + 2;
  const int maxW = SCREEN_W - 2 * UI_LIST_LEFT;

  String l1, l2;
  splitListLabelForDisplay(item, maxW, l1, l2);
  u8g2.setCursor(UI_LIST_LEFT, y);
  u8g2.print(l1.c_str());
  if (l2.length() > 0) {
    y += lineH;
    u8g2.setCursor(UI_LIST_LEFT, y);
    u8g2.print(l2.c_str());
  }

  u8g2.setFont(MAIN_FONT);
  if (hint && hint[0]) {
    y += lineH + 2;
    u8g2.setCursor(UI_LIST_LEFT, y);
    u8g2.print(hint);
  }

  // Two option rows, anchored above the key legend.
  const int rowH = 14;
  const int rowX = UI_LIST_LEFT - 2;
  const int rowW = SCREEN_W - 2 * rowX;
  const int legendBaseline = SCREEN_H - 2;
  const int row1Top = legendBaseline - 9 - rowH;
  const int row0Top = row1Top - rowH - 1;
  const char* opts[2] = { optAction, optSafe };
  const int tops[2] = { row0Top, row1Top };
  u8g2.setFont(BOLD_FONT);
  int optAscent = u8g2.getFontAscent();
  for (int i = 0; i < 2; i++) {
    int baseline = tops[i] + (rowH + optAscent) / 2;
    if (i == selected) {
      gfx.fillRoundRect(rowX, tops[i], rowW, rowH, 3, 1);
      u8g2.setForegroundColor(0);
      u8g2.setBackgroundColor(1);
      u8g2.setCursor(rowX + 6, baseline);
      u8g2.print("> ");
      u8g2.print(opts[i]);
      u8g2.setForegroundColor(1);
      u8g2.setBackgroundColor(0);
    } else {
      gfx.drawRoundRect(rowX, tops[i], rowW, rowH, 3, 1);
      u8g2.setCursor(rowX + 6 + u8g2.getUTF8Width("> "), baseline);
      u8g2.print(opts[i]);
    }
  }

  drawCenteredLegend("1x: wechseln   2x: ausw\xC3\xA4hlen", legendBaseline);

  u8g2.setFont(MAIN_FONT);
  display.update();
}

// Blocking variant for dialogs started from the UI.
// Returns true if the action option (not the safe one) was confirmed.
static bool runChoiceDialog(const char* title, const String& item, const char* hint,
                            const char* optAction, const char* optSafe,
                            uint32_t timeoutMs = 30000) {
  int selected = 1;
  drawChoiceDialog(title, item, hint, optAction, optSafe, selected);
  resetInputFrontend();

  uint32_t lastInput = millis();
  while ((uint32_t)(millis() - lastInput) < timeoutMs) {
    btns.poll();
    if (btns.shortClick) {
      selected = 1 - selected;
      lastInput = millis();
      drawChoiceDialog(title, item, hint, optAction, optSafe, selected);
    } else if (btns.doubleClick) {
      resetInputFrontend();
      return selected == 0;
    } else if (btns.longClick || btns.tripleClick) {
      resetInputFrontend();
      return false;
    }
    delay(10);
  }
  resetInputFrontend();
  return false;
}

static String bookDisplayName(const String& path) {
  String leaf = stripTxtExt(lastPathComponent(path));
  return prettyTitle(leaf);
}

static void drawUploading(const String& name) {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int maxW = SCREEN_W - 2 * MARGIN_X;
  int y = drawSectionHeader("USB Upload", true);
  y += lineH;

  u8g2.setFont(BOLD_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Uploading ...");
  y += lineH;
  u8g2.setFont(MAIN_FONT);

  String show = name;
  while (show.length() > 0 && u8g2.getUTF8Width(show.c_str()) > maxW) show.remove(show.length() - 1);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print(show.c_str());
  y += lineH * 2;

  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Please wait ...");
  display.update();
}

static void drawUploadDone(const String& name) {
  prepareMenuFrame();
  u8g2.setFont(MAIN_FONT);
  int ascent = u8g2.getFontAscent();
  int descent = u8g2.getFontDescent();
  int lineH = (ascent - descent) + g_settings.lineGap + 1;
  int maxW = SCREEN_W - 2 * MARGIN_X;
  int y = drawSectionHeader("USB Upload", true);
  y += lineH;

  u8g2.setFont(BOLD_FONT);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Upload complete");
  y += lineH;
  u8g2.setFont(MAIN_FONT);

  String show = name;
  while (show.length() > 0 && u8g2.getUTF8Width(show.c_str()) > maxW) show.remove(show.length() - 1);
  u8g2.setCursor(MARGIN_X, y);
  u8g2.print(show.c_str());
  y += lineH * 2;

  u8g2.setCursor(MARGIN_X, y);
  u8g2.print("Saved to the reader.");
  display.update();
}

static void executePendingDelete() {
  String needle = g_serUp.pendingName;
  String path = g_serUp.pendingDelPath;
  g_serUp.pendingName = "";
  g_serUp.pendingDelPath = "";
  g_serUp.pendingDelLeaf = "";
  g_serUp.phase = SERUP_IDLE;

  if (path.length() == 0 || !FS.exists(path)) {
    Serial.print("PALA:ERR:Not found:");
    Serial.println(needle);
    Serial.flush();
    redrawLibraryIfVisible();
    return;
  }
  if (g_reader.currentBookPath == path) {
    clearCurrentBookState();
    resetPreviewState();
    syncWakeState(false);
  }
  FS.remove(path);
  deleteBookMetadata(path);
  resetOffsetCache();
  loadBooks();
  Serial.print("PALA:OKDEL:");
  Serial.println(needle);
  Serial.flush();
  redrawLibraryIfVisible();
}

// Fast uploads: the PC asks for the higher speed with PALA:BAUD and sends a book in
// blocks. A block is only written to flash once all of it is here, because nothing
// can be received during a flash write. Without a sign of life the reader goes back
// to the normal speed, so that every other program still reaches it.
static const uint32_t SERUP_BAUD = 115200;
static const uint32_t SERUP_FAST_BAUD = 460800;
static const size_t SERUP_FAST_BLOCK = 4096;

static void setSerialSpeed(bool fast) {
  if (fast == g_serUp.fast) return;
  Serial.flush();
  Serial.updateBaudRate(fast ? SERUP_FAST_BAUD : SERUP_BAUD);
  Serial.setRxFIFOFull(fast ? 64 : 120);   // 120 is the default
  g_serUp.fast = fast;
  g_serUp.fastMs = millis();
  g_serUp.lineBuf = "";
}

static void pollSerialUpload() {
  if (g_serUp.fast && g_serUp.phase == SERUP_IDLE && !Serial.available() &&
      (uint32_t)(millis() - g_serUp.fastMs) > 3000UL) {
    setSerialSpeed(false);
  }

  if (g_serUp.phase == SERUP_RESYNC) {
    while (Serial.available()) {
      char c = (char)Serial.read();
      if (c == '\n') {
        String line = g_serUp.lineBuf;
        g_serUp.lineBuf = "";
        line.trim();
        if (line.startsWith("PALA:FROM:")) {
          String offStr = line.substring(10);
          uint64_t offNum = 0;
          for (size_t i = 0; i < offStr.length(); i++) {
            char d = offStr[i];
            if (d < '0' || d > '9') { offNum = 0; break; }
            offNum = offNum * 10 + (uint64_t)(d - '0');
          }
          if (offNum == g_serUp.receivedBytes) {
            g_serUp.lastByteMs = millis();
            g_serUp.waiting = 0;
            g_serUp.phase = SERUP_DATA;
            return;
          }
        }
      } else {
        g_serUp.lineBuf += c;
        if (g_serUp.lineBuf.length() > 64) g_serUp.lineBuf = "";
      }
    }
    if ((uint32_t)(millis() - g_serUp.lastByteMs) > (g_serUp.fast ? 5000UL : 120000UL)) {
      setSerialSpeed(false);
      abortSerialUpload("Resync timeout");
    }
    return;
  }

  if (g_serUp.phase == SERUP_IDLE) {
    while (Serial.available()) {
      char c = (char)Serial.read();
      if (c == '\n') {
        String line = g_serUp.lineBuf;
        g_serUp.lineBuf = "";
        line.trim();
        markUserActivity();
        if (line.startsWith("PALA:")) g_serUp.fastMs = millis();

        if (line.startsWith("PALA:BAUD:")) {
          const uint32_t baud = (uint32_t)line.substring(10).toInt();
          if (baud == SERUP_BAUD || baud == SERUP_FAST_BAUD) {
            Serial.println("PALA:OKBAUD");
            Serial.flush();
            setSerialSpeed(baud == SERUP_FAST_BAUD);
          } else {
            Serial.println("PALA:ERR:Bad speed");
            Serial.flush();
          }
          break;
        }
        if (line.equalsIgnoreCase("PALA:CLEAR_QUOTES")) {
          File f = FS.open("/.zitate_log.txt", "w"); // Öffnen im Schreibmodus "w" leert die Datei auf 0 Bytes
          if (f) {
            f.close();
            Serial.println("PALA:OKCLEAR");
          } else {
            Serial.println("PALA:ERR:Clear failed");
          }
          Serial.flush();
          break;
        }

        // --- ZITATE AUSLESEN UEBER USB ---
        if (line.startsWith("PALA:READ:")) {
          String readPath = line.substring(10);
          readPath.trim();
          File rf = FS.open(readPath, "r");
          if (rf) {
            Serial.println("PALA:READ:START");
            while (rf.available()) {
              Serial.write(rf.read());
            }
            rf.close();
            Serial.println("\nPALA:READ:END");
            Serial.flush();
          } else {
            Serial.println("PALA:ERR:File not found");
            Serial.flush();
          }
          break;
        }
        // PALA:DATE:<local date and time in seconds since 1970>, for the reading plan
        if (line.startsWith("PALA:DATE:")) {
          const int64_t seconds = strtoll(line.substring(10).c_str(), nullptr, 10);
          if (seconds > 1735689600LL && seconds < 4102444800LL) {
            const uint32_t before = planToday();
            setPlanClock(seconds);
            Serial.println("PALA:OKDATE");
            Serial.flush();
            if (before != planToday()) redrawLibraryIfVisible();
          } else {
            Serial.println("PALA:ERR:Bad date");
            Serial.flush();
          }
          break;
        }
        if (line.equalsIgnoreCase("PALA:INFO")) {
          updateBatteryCached(true);
          Serial.print("PALA:INFO:firmware=");
          Serial.print(FW_VERSION);
          Serial.print(";voltage=");
          Serial.print(g_battery.filteredV, 2);
          Serial.print(";percent=");
          Serial.print(g_battery.pctShown);
          Serial.print(";battery_valid=");
          Serial.print(g_battery.valid ? 1 : 0);
          Serial.print(";sleep_secs=");
          Serial.print(g_settings.sleepSecs);
          Serial.print(";books=");
          Serial.print(g_library.bookCount);
          Serial.print(";free=");
          Serial.print((uint64_t)fsFreeBytesSafe());
          Serial.print(";total=");
          Serial.print((uint64_t)fsTotalBytesSafe());
          Serial.print(";replace=1");     // knows PALA:SIZES and PALA:REP
          Serial.print(";plan=1");        // knows reading plans and PALA:DATE
          Serial.print(";fast=");         // knows PALA:BAUD
          Serial.println(SERUP_FAST_BAUD);
          Serial.flush();
          break;
        }
        if (line.equalsIgnoreCase("PALA:LIST")) {
          loadBooks();
          for (int i = 0; i < g_library.bookCount; i++) {
            Serial.print("PALA:BOOK:");
            Serial.println(lastPathComponent(String(g_library.books[i].path)));
          }
          Serial.print("PALA:LISTEND:");
          Serial.println(g_library.bookCount);
          Serial.flush();
          break;
        }
        // Size and reading position of every book. The size lets the PC notice books
        // that were damaged by an older firmware.
        // PALA:SIZE:<bytes>:<position in 1/1000 or -1>:<name>
        if (line.equalsIgnoreCase("PALA:SIZES")) {
          loadBooks();
          for (int i = 0; i < g_library.bookCount; i++) {
            String path = String(g_library.books[i].path);
            File bf = FS.open(path, "r");
            Serial.print("PALA:SIZE:");
            Serial.print(bf ? (uint32_t)bf.size() : 0);
            Serial.print(":");
            Serial.print(savedPermilleForBook(path));
            Serial.print(":");
            Serial.println(lastPathComponent(path));
            if (bf) bf.close();
          }
          Serial.print("PALA:SIZEEND:");
          Serial.println(g_library.bookCount);
          Serial.flush();
          break;
        }
        if (line.startsWith("PALA:DEL:")) {
          String delName = line.substring(9);
          delName.trim();
          loadBooks();
          String delPath;
          for (int i = 0; i < g_library.bookCount; i++) {
            String leaf = lastPathComponent(String(g_library.books[i].path));
            String pretty = prettyRelativeLabel(leaf);
            String prettyTxt = pretty + ".txt";
            if (delName != leaf && delName != pretty && delName != prettyTxt) continue;
            delPath = String(g_library.books[i].path);
            break;
          }
          if (delPath.length() == 0) {
            Serial.print("PALA:ERR:Not found:");
            Serial.println(delName);
            Serial.flush();
            break;
          }
          g_serUp.pendingName = delName;
          g_serUp.pendingDelPath = delPath;
          g_serUp.pendingDelLeaf = lastPathComponent(delPath);
          // Requested by the PC (sync): delete right away, no confirmation.
          executePendingDelete();
          break;
        }
        // PALA:REP replaces the text of a book; reading position, bookmarks and
        // building site stay.
        const bool replace = line.startsWith("PALA:REP:");
        if (!replace && !line.startsWith("PALA:UP:")) break;
        String rest = line.substring(replace ? 9 : 8);
        int colon = rest.lastIndexOf(':');
        if (colon <= 0) continue;
        String name = rest.substring(0, colon);
        String sizeStr = rest.substring(colon + 1);
        uint64_t sizeNum = 0;
        for (size_t i = 0; i < sizeStr.length(); i++) {
          char d = sizeStr[i];
          if (d < '0' || d > '9') { sizeNum = 0; break; }
          sizeNum = sizeNum * 10 + (uint64_t)(d - '0');
        }
        if (name.length() == 0 || sizeNum == 0 || sizeNum > (uint64_t)fsTotalBytesSafe() * 2) {
          abortSerialUpload("Bad header");
          break;
        }

        loadBooks();
        if (!replace && g_library.bookCount >= MAX_BOOKS) {
          abortSerialUpload("Library full");
          break;
        }
        size_t freeBytes = fsFreeBytesSafe();

        g_serUp.finalName = sanitizeUploadedFilename(name);
        String upPath = "/books/" + g_serUp.finalName;
        if (replace) {
          upPath = "";
          for (int i = 0; i < g_library.bookCount && upPath.length() == 0; i++) {
            String path = String(g_library.books[i].path);
            if (lastPathComponent(path) == g_serUp.finalName) upPath = path;
          }
          if (upPath.length() == 0) {
            abortSerialUpload("Not found");
            break;
          }
        } else if (FS.exists(upPath)) {
          abortSerialUpload("Already exists");
          break;
        }
        if (freeBytes < sizeNum + 8192) {
          abortSerialUpload("Not enough space");
          break;
        }

        String tmpPath = upPath + ".tmp";
        if (FS.exists(tmpPath)) FS.remove(tmpPath);
        g_serUp.tmpFile = FS.open(tmpPath, "w");
        if (!g_serUp.tmpFile) {
          g_serUp.tmpPath = "";
          g_serUp.finalName = "";
          abortSerialUpload("Cannot create temp file");
          break;
        }
        g_serUp.tmpPath = tmpPath;
        g_serUp.lastByteMs = millis();
        g_serUp.totalBytes = sizeNum;
        g_serUp.pendingUtf8Tail = "";
        g_serialCompactor.reset();
        g_serUp.receivedBytes = 0;
        g_serUp.inBlock = false;
        g_serUp.waiting = 0;
        g_serUp.phase = SERUP_DATA;
        markUserActivity();
        Serial.print("PALA:OK:");
        Serial.println(g_serUp.finalName);
        Serial.flush();
        g_serUp.screenShown = true;
        drawUploading(g_serUp.finalName);
        break;
      } else if (g_serUp.lineBuf.length() < 256) {
        g_serUp.lineBuf += c;
      } else {
        g_serUp.lineBuf = "";
      }
    }
    return;
  }


  if (g_serUp.phase == SERUP_DATA) {
    while (g_serUp.receivedBytes < g_serUp.totalBytes) {
      size_t avail = (size_t)Serial.available();
      if (avail == 0) break;
      if (g_serUp.fast) {
        // The rest of the block that begins at the last confirmed byte
        const uint64_t blockEnd = min(g_serUp.totalBytes,
            (g_serUp.receivedBytes / SERUP_FAST_BLOCK + 1) * (uint64_t)SERUP_FAST_BLOCK);
        const size_t want = (size_t)(blockEnd - g_serUp.receivedBytes);
        if (!g_serUp.inBlock && avail < want) {
          if (avail != g_serUp.waiting) {
            g_serUp.waiting = avail;
            g_serUp.lastByteMs = millis();
          }
          break;
        }
        g_serUp.inBlock = true;
        if (avail > want) avail = want;
      }
      if (avail > 512) avail = 512;
      uint8_t buf[512];
      int r = Serial.read(buf, avail);
      if (r <= 0) {
        if ((uint32_t)(millis() - g_serUp.lastByteMs) > 60000UL) {
          abortSerialUpload("Timeout");
        }
        return;
      }
      g_serUp.lastByteMs = millis();
      markUserActivity();

      String combo = g_serUp.pendingUtf8Tail + String((const char*)buf, r);
      if (combo.indexOf("PALA:NOPE") >= 0) {
        abortSerialUpload("Cancelled");
        return;
      }

      String chunk = combo;
      int cut = utf8CompletePrefixLen(chunk);
      g_serUp.pendingUtf8Tail = chunk.substring(cut);
      chunk = chunk.substring(0, cut);
      if (chunk.length() > 0) {
        g_serUp.tmpFile.print(g_serialCompactor.feed(normalizeTypography(chunk)));
      }
      g_serUp.receivedBytes += r;
      if (g_serUp.fast && g_serUp.receivedBytes < g_serUp.totalBytes &&
          g_serUp.receivedBytes % SERUP_FAST_BLOCK != 0) continue;
      g_serUp.inBlock = false;
      g_serUp.waiting = 0;
      Serial.print("PALA:ACK:");
      Serial.println((uint32_t)g_serUp.receivedBytes);
      Serial.flush();
      if (g_serUp.receivedBytes >= g_serUp.totalBytes) break;
    }

    if (g_serUp.receivedBytes < g_serUp.totalBytes) {
      if ((uint32_t)(millis() - g_serUp.lastByteMs) > 120000UL) {
        abortSerialUpload("Timeout");
      } else if ((uint32_t)(millis() - g_serUp.lastByteMs) > 300UL) {
        // Bytes were lost in transit (flash write masked the UART). Ask the PC
        // to re-send everything from the last confirmed offset.
        g_serUp.phase = SERUP_RESYNC;
        g_serUp.lineBuf = "";
        while (Serial.available()) Serial.read();
        Serial.print("PALA:RSYNC:");
        Serial.println((uint32_t)g_serUp.receivedBytes);
        Serial.flush();
      }
      return;
    }

    if (g_serUp.receivedBytes >= g_serUp.totalBytes) {
      g_serUp.tmpFile.print(g_serialCompactor.feed(normalizeTypography(g_serUp.pendingUtf8Tail)));
      g_serUp.pendingUtf8Tail = "";
      g_serUp.tmpFile.close();
      g_serUp.tmpFile = File();

      String finalPath = g_serUp.tmpPath.substring(0, g_serUp.tmpPath.length() - 4);
      if (FS.exists(finalPath)) {
        if (g_reader.currentBookPath == finalPath) {
          if (mode == MODE_READER) saveProgressThrottled(true);
          clearCurrentBookState();   // an open file can't be removed
        }
        FS.remove(finalPath);
        String chapPath = chapterCachePathForBook(finalPath);
        if (FS.exists(chapPath)) FS.remove(chapPath);
      }
      if (FS.rename(g_serUp.tmpPath, finalPath)) {
        g_serUp.phase = SERUP_IDLE;
        g_serUp.screenShown = false;
        g_serUp.tmpPath = "";
        loadBooks();
        if (g_reader.currentBookPath == finalPath) clearCurrentBookState();
        Serial.print("PALA:DONE:");
        Serial.println(g_serUp.finalName);
        Serial.flush();
        markUserActivity();

        mode = MODE_LIBRARY;
        g_serUp.uploadDoneMs = millis();
        drawUploadDone(g_serUp.finalName);
        g_serUp.fastMs = millis();
      } else {
        abortSerialUpload("Failed to finalize");
      }
    }
  }
}

// ============================================================================
//  Sleep handling
// ============================================================================
static void drawSleepBatteryInfo() {
  updateBatteryCached(false);
  if (!g_battery.valid) return;

  int pct = g_battery.pctShown;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;

  const bool low = (pct < 10);
  const int baseY = SCREEN_H - 8;
  u8g2.setFont(u8g2_font_6x10_tf);

  char pbuf[8];
  snprintf(pbuf, sizeof(pbuf), "%d%%", pct);

  const char* msg = low ? "Please charge!" : nullptr;
  int wTxt = u8g2.getUTF8Width(pbuf);
  int wMsg = msg ? u8g2.getUTF8Width(msg) : 0;

  const int iconW = 18;
  const int iconH = 9;

  if (low) {
    const int triW = 16;
    int totalW = triW + 6 + wTxt + 8 + wMsg;
    int x = (SCREEN_W - totalW) / 2;
    if (x < 0) x = 0;

    int txC = x + (triW / 2);
    gfx.fillTriangle(txC, baseY - 12, x, baseY, x + triW, baseY, 1);
    gfx.fillRect(txC - 1, baseY - 9, 2, 5, 0);
    gfx.fillRect(txC - 1, baseY - 2, 2, 2, 0);

    u8g2.setCursor(x + triW + 6, baseY);
    u8g2.print(pbuf);

    u8g2.setCursor(x + triW + 6 + wTxt + 8, baseY);
    u8g2.print(msg);
  } else {
    int totalW = iconW + 4 + wTxt;
    int x = (SCREEN_W - totalW) / 2;
    if (x < 0) x = 0;

    int yIcon = baseY - iconH + 1;
    gfx.drawRect(x, yIcon, iconW, iconH, 1);
    gfx.fillRect(x + iconW, yIcon + 2, 2, iconH - 4, 1);
    int fillW = ((iconW - 2) * pct) / 100;
    if (fillW > 0) gfx.fillRect(x + 1, yIcon + 1, fillW, iconH - 2, 1);

    u8g2.setCursor(x + iconW + 4, baseY);
    u8g2.print(pbuf);
  }

  u8g2.setFont(MAIN_FONT);
}

static void drawSleepScreen() {
  display.fastmodeOff();
  display.clear();
  beginPageCanvas();

  if (planetLockScreenOn()) {
    drawPlanetLockScreen();
    display.update();
    return;
  }

  File sf = FS.open("/sleep.bin", "r");
  if (sf && sf.size() >= 3904) {
    static uint8_t sleepBuf[3904];
    sf.read(sleepBuf, 3904);
    sf.close();
    gfx.fillScreen(1);
    gfx.drawXBitmap(0, 0, sleepBuf, SCREEN_W, SCREEN_H, 0);
  } else {
    if (sf) sf.close();
    gfx.fillScreen(0);
    u8g2.setForegroundColor(1);
    u8g2.setFont(u8g2_font_logisoso58_tf);
    const char* word = "PALA";
    int w = u8g2.getUTF8Width(word);
    int asc = u8g2.getFontAscent();
    int dsc = u8g2.getFontDescent();
    int x = (SCREEN_W - w) / 2;
    if (x < 0) x = 0;
    int baseline = SCREEN_H / 2 + (asc + dsc) / 2;
    u8g2.setCursor(x, baseline);
    u8g2.print(word);
    u8g2.setFont(MAIN_FONT);
  }

  drawSleepBatteryInfo();
  display.update();
}

static void goToSleep() {
  if (!ENABLE_DEEP_SLEEP) return;

  if (g_bookmarkUi.previewActive) {
    int tmpPage = g_reader.pageIndex;
    g_reader.pageIndex = g_bookmarkUi.previewSavedPage;
    saveProgressThrottled(true);
    savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
    g_reader.pageIndex = tmpPage;
  } else if (mode == MODE_READER || (mode == MODE_BUILD && g_build.inReader)) {
    saveProgressThrottled(true);
    savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
  }

  delay(50);

  bool wasReading = (mode == MODE_READER || mode == MODE_BM_PREVIEW || mode == MODE_PLAN || (mode == MODE_BUILD && g_build.inReader)) && g_reader.currentBookPath.length() > 0;
  syncWakeState(wasReading);
  savePig();
  if (mode == MODE_PIG && g_pig.phase == PIG_PLAY) prefs.putInt("wake_mode", 3);
  safeCloseCurrentBook();
  drawSleepScreen();
  enterDeepSleep();
}

// The screen is drawn and everything is saved.
static void enterDeepSleep() {
  delay(600);

  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);
  delay(100);
  esp_wifi_stop();
  btStop();

  Platform::prepareToSleep();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

  // FIXED: Pin explizit im Pull-Up halten, damit Kriechstrom/Spannungsabfall ihn nicht auf LOW zieht
  pinMode(BTN, INPUT_PULLUP);
  gpio_hold_en((gpio_num_t)BTN);
  gpio_deep_sleep_hold_en();

  esp_sleep_enable_ext0_wakeup((gpio_num_t)BTN, 0);
  // Wake up shortly to show the next damage level on the lock screen
  uint32_t redrawIn = planetSecondsToDecay();
  if (redrawIn > 0) esp_sleep_enable_timer_wakeup((uint64_t)redrawIn * 1000000ULL);
  delay(100);
  esp_deep_sleep_start();
}

// ============================================================================
//  Setup
// ============================================================================
void setup() {
  // FIXED: Pin-Hold aus dem Deep Sleep freigeben
  gpio_hold_dis((gpio_num_t)BTN);
  gpio_deep_sleep_hold_dis();

  Serial.setRxBufferSize(SERUP_FAST_BLOCK + 1024);   // a whole block while the display is drawn
  Serial.begin(SERUP_BAUD);
  delay(200);
  setCpuFrequencyMhz(240);

  pinMode(BTN, INPUT_PULLUP);

  // FIXED: Warten, falls der Button beim Aufwachen noch gedrückt gehalten wird
  uint32_t waitStart = millis();
  while (digitalRead(BTN) == LOW && (millis() - waitStart) < 1000) {
    delay(10);
  }

  attachInterrupt(digitalPinToInterrupt(BTN), btnISR, CHANGE);

  u8g2.begin(gfx);
  invalidateMetrics();
  (void)getMetrics();
  resetOffsetCache();

#if HAS_BATTERY
  adcSetupOnce();
  pinMode(BAT_ADC_CTRL, INPUT);
  updateBatteryCached(true);
#endif

  display.fastmodeOff();
  display.clear();

  if (!fsBegin()) {
    drawCenter("FS mount failed", "Reflash / reset needed");
    return;
  }
  ensureBooksDir();

  {
    uint64_t chipId = ESP.getEfuseMac();
    snprintf(AP_SSID, sizeof(AP_SSID), "PALA-%06llX", chipId & 0xFFFFFFULL);
  }

  prefs.begin("ereader", false);
  loadSettings();
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) {
    // Nobody pressed the button: only refresh the lock screen
    drawSleepScreen();
    enterDeepSleep();
    return;
  }
  loadBooks();
  registerWebRoutes();
  markUserActivity();

  bool restored = false;
  if (prefs.getInt("wake_mode", 0) == 3) {
    prefs.putInt("wake_mode", 0);
    enterPig();
    resetInputFrontend();
    restored = true;
  }
  if (!restored && prefs.getInt("wake_mode", 0) == 1) {
    String wp = prefs.getString("wake_path", "");
    if (wp.length() > 0) {
      for (int i = 0; i < g_library.bookCount; i++) {
        if (strcmp(g_library.books[i].path, wp.c_str()) == 0) {
          if (openBookByIndex(i)) {
            resetPreviewState();
            resetInputFrontend();
            if (planActive() && !g_plan.reading) {
              planShowList(PLAN_DUE);
            } else {
              mode = MODE_READER;
              g_reader.pageTurnsSinceFull = FULL_REFRESH_EVERY_N_PAGES;
              renderCurrentPage();
            }
            restored = true;
          }
          break;
        }
      }
    }
  }

  if (!restored) {
    drawLibrary();
    resetInputFrontend();
  }
}

// ============================================================================
//  Mode handlers
// ============================================================================
static void deleteBookFile(const String& path) {
  if (g_reader.currentBookPath == path) {
    clearCurrentBookState();
    resetPreviewState();
    syncWakeState(false);
  }
  if (FS.exists(path)) FS.remove(path);
  deleteBookMetadata(path);
  resetOffsetCache();
  loadBooks();
}

// Open the flat "Books" list and preselect the given book (if present).
static void enterBooksList(const String& selectPath) {
  safeCloseCurrentBook();
  resetPreviewState();
  syncWakeState(false);
  mode = MODE_LIBRARY;
  g_library.currentFolder = "";
  g_library.selectedItem = 0;
  g_library.booksFolderMode = (g_library.bookCount > 0);
  g_library.appsMode = false;
  for (int i = 0; i < g_library.bookCount; i++) {
    if (selectPath == g_library.books[i].path) { g_library.selectedItem = i; break; }
  }
  drawLibrary();
}

// Open the "Apps" list and preselect the given app.
static void enterAppsList(LibraryEntryType app) {
  mode = MODE_LIBRARY;
  g_library.booksFolderMode = false;
  g_library.appsMode = true;
  buildLibraryEntries();
  g_library.selectedItem = 0;
  for (int i = 0; i < g_library.entryCount; i++) {
    if (g_library.entryTypes[i] == app) { g_library.selectedItem = i; break; }
  }
  drawLibrary();
}

static void handleModeUpload() {
  server.handleClient();
  bool timeout = (uint32_t)(millis() - g_upload.startedMs) > UPLOAD_AUTO_EXIT_MS;
  if (btns.shortClick || timeout) stopUploadModeToLibrary();
}

static void handleModeAbout() {
  if (btns.shortClick || btns.doubleClick || btns.longClick || btns.quadClick) {
    mode = MODE_LIBRARY;
    drawLibrary();
  }
}

static void handleModeBookmarkBookSelect() {
  if (g_library.bookCount == 0) {
    if (btns.anyClick()) {
      mode = MODE_LIBRARY;
      drawLibrary();
    }
    return;
  }

  if (btns.shortClick) {
    g_bookmarkUi.bookIndex++;
    if (g_bookmarkUi.bookIndex >= g_library.bookCount) g_bookmarkUi.bookIndex = 0;
    drawBookmarksBookSelect();
    return;
  }

  if (btns.longClick) {
    g_bookmarkUi.bookIndex--;
    if (g_bookmarkUi.bookIndex < 0) g_bookmarkUi.bookIndex = g_library.bookCount - 1;
    drawBookmarksBookSelect();
    return;
  }

  if (btns.doubleClick) {
    g_bookmarkUi.selectedIndex = 0;
    mode = MODE_BM_LIST;
    drawBookmarksList();
  }
}

static void handleModeBookmarkList() {
  String key = prefKeyForBook(String(g_library.books[g_bookmarkUi.bookIndex].path));
  g_bookmarkUi.count = loadBookmarksForKey(key, g_bookmarkUi.pages, g_bookmarkUi.offsets);
  if (g_bookmarkUi.selectedIndex >= (int)g_bookmarkUi.count) g_bookmarkUi.selectedIndex = max(0, (int)g_bookmarkUi.count - 1);

  if (btns.shortClick) {
    if (g_bookmarkUi.count > 0) {
      g_bookmarkUi.selectedIndex++;
      if (g_bookmarkUi.selectedIndex >= (int)g_bookmarkUi.count) g_bookmarkUi.selectedIndex = 0;
    }
    drawBookmarksList();
    return;
  }

  if (btns.doubleClick) {
    if (g_bookmarkUi.count == 0) return;

    String previewPath = String(g_library.books[g_bookmarkUi.bookIndex].path);
    if (g_reader.currentBookPath == previewPath && g_reader.currentBookKey.length() > 0) {
      g_bookmarkUi.previewSavedPage = g_reader.pageIndex;
    } else {
      String previewKey = prefKeyForBook(previewPath);
      g_bookmarkUi.previewSavedPage = prefs.getInt((previewKey + "_p").c_str(), 0);
    }

    if (openBookByIndex(g_bookmarkUi.bookIndex)) {
      g_bookmarkUi.previewActive = true;
      g_reader.pageIndex = (int)g_bookmarkUi.pages[g_bookmarkUi.selectedIndex];
      if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
      mode = MODE_BM_PREVIEW;
      renderCurrentPage();
    } else {
      mode = MODE_LIBRARY;
      drawLibrary();
    }
    return;
  }

  if (btns.longClick) {
    mode = MODE_BM_BOOK_SELECT;
    drawBookmarksBookSelect();
    return;
  }
}

static void handleModeBookmarkPreview() {
  if (btns.tripleClick) {
    g_bookmarkUi.previewActive = false;
    g_reader.pageIndex = g_bookmarkUi.previewSavedPage;
    mode = MODE_READER;
    renderCurrentPage();
    return;
  }

  if (btns.longClick) {
    g_bookmarkUi.previewActive = false;
    saveProgressThrottled(true);
    savePageOffsetCacheForBook(g_reader.currentBookPath, g_reader.file.size());
    mode = MODE_READER;
    renderCurrentPage();
    return;
  }

  if (btns.doubleClick) {
    if (g_reader.pageIndex > 0) {
      g_reader.pageIndex--;
      g_reader.pageTurnsSinceFull++;
      renderCurrentPage();
    }
    return;
  }

  if (btns.shortClick) {
    int oldPage = g_reader.pageIndex;
    g_reader.pageIndex++;
    ensureOffsetsUpTo(g_reader.pageIndex);
    if (g_reader.eofReached && g_reader.pageIndex >= g_reader.knownPages) g_reader.pageIndex = g_reader.knownPages - 1;
    if (g_reader.pageIndex < 0) g_reader.pageIndex = 0;
    if (g_reader.pageIndex != oldPage) {
      g_reader.pageTurnsSinceFull++;
      renderCurrentPage();
    }
    return;
  }
}

static void handleModeLibrary() {
  buildLibraryEntries();
  int totalItems = g_library.entryCount;

  // Long click on a book: ask before deleting it.
  if (btns.longClick) {
    if (g_library.selectedItem >= 0 && g_library.selectedItem < g_library.entryCount) {
      LibraryEntryType entryType = g_library.entryTypes[g_library.selectedItem];
      int entryRef = g_library.entryRefs[g_library.selectedItem];

      if (entryType == LIB_ENTRY_BOOK && entryRef >= 0 && entryRef < g_library.bookCount) {
        String fileToDelete = String(g_library.books[entryRef].path);
        if (runChoiceDialog("Buch l\xC3\xB6schen?", bookDisplayName(fileToDelete),
                            planetUnfinished(prefKeyForBook(fileToDelete)) ? "Auch der Bauplatz geht weg."
                                                                           : "Wird vom Pala entfernt.",
                            "L\xC3\xB6schen", "Behalten")) {
          deleteBookFile(fileToDelete);
          if (g_library.bookCount == 0) g_library.booksFolderMode = false;
        }
        drawLibrary();
        return;
      }
    }
    return;
  }

  if (btns.shortClick) {
    g_library.selectedItem++;
    if (g_library.selectedItem >= totalItems) g_library.selectedItem = 0;
    drawLibrary();
    return;
  }

  if (!btns.doubleClick) return;
  if (g_library.selectedItem < 0 || g_library.selectedItem >= g_library.entryCount) {
    drawLibrary();
    return;
  }

  LibraryEntryType entryType = g_library.entryTypes[g_library.selectedItem];
  int entryRef = g_library.entryRefs[g_library.selectedItem];

  if (entryType == LIB_ENTRY_FOLDER) {
    bool expanded = isFolderExpanded(entryRef);
    setFolderExpanded(entryRef, !expanded);
    drawLibrary();
    return;
  }

  if (entryType == LIB_ENTRY_BOOKS) {
    g_library.booksFolderMode = true;
    g_library.selectedItem = 0;
    drawLibrary();
    return;
  }

  if (entryType == LIB_ENTRY_BOOK) {
    if (openBookByIndex(entryRef)) {
      resetPreviewState();
      if (planActive()) {
        planShowList(PLAN_DUE);
      } else {
        mode = MODE_READER;
        renderCurrentPage();
      }
    } else {
      drawCenter("Open failed", "Try upload again");
      delay(600);
      drawLibrary();
    }
    return;
  }

  if (entryType == LIB_ENTRY_BOOKMARKS) {
    g_bookmarkUi.bookIndex = 0;
    mode = MODE_BM_BOOK_SELECT;
    drawBookmarksBookSelect();
    return;
  }

  if (entryType == LIB_ENTRY_LIST) {
    g_list.selectedIndex = 0;
    mode = MODE_LIST;
    drawListScreen();
    return;
  }

  if (entryType == LIB_ENTRY_ABOUT) {
    mode = MODE_ABOUT;
    drawAbout();
    return;
  }

  if (entryType == LIB_ENTRY_APPS) {
    enterAppsList(LIB_ENTRY_PLANET);
    return;
  }

  if (entryType == LIB_ENTRY_PLANET) {
    enterPlanet();
    return;
  }

  if (entryType == LIB_ENTRY_PIG) {
    enterPig();
    return;
  }

  if (entryType == LIB_ENTRY_SETTINGS) {
    g_settingsUi.selectedIndex = 0;
    mode = MODE_SETTINGS;
    drawSettings();
    return;
  }

  startUploadMode();
}

// ============================================================================
//  Apps: shared helpers
// ============================================================================
static void drawCenteredText(const uint8_t* font, const char* text, int baseline) {
  u8g2.setFont(font);
  u8g2.setCursor((SCREEN_W - u8g2.getUTF8Width(text)) / 2, baseline);
  u8g2.print(text);
}

static void drawDie(int x, int y, int size, int value) {
  gfx.fillRoundRect(x, y, size, size, size / 6, 1);
  gfx.fillRoundRect(x + 2, y + 2, size - 4, size - 4, size / 6 - 1, 0);

  int c = size / 2;
  int d = size / 4;
  int pip = size / 11;
  auto dot = [&](int dx, int dy) { gfx.fillCircle(x + c + dx * d, y + c + dy * d, pip, 1); };
  if (value % 2 == 1) dot(0, 0);
  if (value >= 2) { dot(-1, -1); dot(1, 1); }
  if (value >= 4) { dot(1, -1); dot(-1, 1); }
  if (value == 6) { dot(-1, 0); dot(1, 0); }
}

// With the radio off the hardware RNG has less entropy; mix in press timing.
static uint32_t randomBelow(uint32_t n) {
  return (esp_random() ^ ((uint32_t)micros() * 2654435761UL)) % n;
}

// ============================================================================
//  Reading statistics
//  A page counts when it is turned forward after STATS_MIN_PAGE_MS. Activity is
//  collected in RAM and saved every few pages and whenever the book is closed.
// ============================================================================
static BookStats loadBookStats(const String& bookKey) {
  uint64_t v = prefs.getULong64((bookKey + "_s").c_str(), 0);
  BookStats st;
  st.bytes = (uint32_t)v;
  st.seconds = (uint32_t)(v >> 32) & 0x7FFFFFFFUL;
  st.finished = (v >> 63) != 0;
  return st;
}

static void saveBookStats(const String& bookKey, const BookStats& st) {
  uint64_t v = ((uint64_t)(st.finished ? 1 : 0) << 63) |
               ((uint64_t)(st.seconds & 0x7FFFFFFFUL) << 32) | st.bytes;
  prefs.putULong64((bookKey + "_s").c_str(), v);
}

static void statsPageShown(uint32_t offset) {
  // A redraw of the same page (quote, dialog) must not restart the clock.
  if (g_stats.pageShownMs != 0 && g_stats.pageOffset == offset) return;
  g_stats.pageShownMs = max((uint32_t)1, (uint32_t)millis());
  g_stats.pageOffset = offset;
  g_stats.moved = true;
}

static void statsPageRead(uint32_t endOffset) {
  if (g_stats.pageShownMs == 0) return;
  uint32_t ms = millis() - g_stats.pageShownMs;
  g_stats.pageShownMs = 0;
  if (ms < STATS_MIN_PAGE_MS || endOffset <= g_stats.pageOffset) return;

  g_stats.furthest = endOffset;
  g_stats.pages++;
  g_stats.ms += min(ms, STATS_MAX_PAGE_MS);
  g_stats.bytes += endOffset - g_stats.pageOffset;
  if (g_stats.pages >= STATS_FLUSH_PAGES) statsFlush();
}

static void statsFlush() {
  if (g_reader.currentBookKey.length() > 0 && (g_stats.moved || g_stats.pages > 0 || g_stats.finished)) {
    if (g_stats.pages > 0 || g_stats.finished) {
      BookStats book = loadBookStats(g_reader.currentBookKey);
      TotalStats total;
      prefs.getBytes("stats_all", &total, sizeof(total));

      uint32_t secs = (g_stats.ms + 500) / 1000;
      book.bytes += g_stats.bytes;
      book.seconds += secs;
      total.pages += g_stats.pages;
      total.seconds += secs;
      if (g_stats.finished && !book.finished) {
        book.finished = true;
        if (planetCounts(g_reader.currentBookKey, g_reader.file.size())) total.finished++;
      }
      saveBookStats(g_reader.currentBookKey, book);
      prefs.putBytes("stats_all", &total, sizeof(total));
    }
    if (prefs.getString("stats_last", "") != g_reader.currentBookPath) {
      prefs.putString("stats_last", g_reader.currentBookPath);
    }
    prefs.putUInt("stats_pos", g_stats.pageOffset);
    updatePlanet();
  }
  g_stats = StatsState();
}

static String statsDuration(uint32_t secs) {
  uint32_t mins = (secs + 30) / 60;
  if (mins < 60) return String(mins) + " min";
  return String(mins / 60) + " h " + String(mins % 60) + " min";
}

static void drawStats() {
  TotalStats total;
  prefs.getBytes("stats_all", &total, sizeof(total));
  String path = prefs.getString("stats_last", "");
  uint32_t pos = prefs.getUInt("stats_pos", 0);
  uint32_t size = 0;
  if (path.length() > 0 && FS.exists(path)) {
    File f = FS.open(path, "r");
    if (f) { size = f.size(); f.close(); }
  }

  prepareMenuFrame();
  int y = drawSectionHeader("Lesestatistik", true) - 2;
  const int maxW = SCREEN_W - 2 * UI_LIST_LEFT;
  auto row = [&](const uint8_t* font, const String& text) {
    u8g2.setFont(font);
    u8g2.setCursor(UI_LIST_LEFT, y);
    u8g2.print(text.c_str());
    y += 12;
  };

  if (size > 0) {
    BookStats book = loadBookStats(prefKeyForBook(path));
    if (pos > size) pos = size;
    int pct = book.finished ? 100 : (int)((uint64_t)pos * 100 / size);

    String name = bookDisplayName(path);
    u8g2.setFont(u8g2_font_helvB08_te);
    while (name.length() > 0 && u8g2.getUTF8Width(name.c_str()) > maxW) name.remove(name.length() - 1);
    name = name.substring(0, utf8CompletePrefixLen(name));
    row(u8g2_font_helvB08_te, name);

    gfx.drawRect(UI_LIST_LEFT, y - 8, maxW, 6, 1);
    gfx.fillRect(UI_LIST_LEFT, y - 8, maxW * pct / 100, 6, 1);
    y += 9;

    row(u8g2_font_helvR08_te, String(pct) + "% gelesen, " + statsDuration(book.seconds) + " Lesezeit");
    if (book.finished) {
      row(u8g2_font_helvR08_te, "Zu Ende gelesen");
    } else if (book.seconds >= STATS_MIN_ESTIMATE_S && book.bytes > 0) {
      uint32_t left = (uint32_t)((uint64_t)(size - pos) * book.seconds / book.bytes);
      row(u8g2_font_helvB08_te, "Noch ca. " + statsDuration(left));
    } else {
      row(u8g2_font_helvR08_te, "Restzeit: erst ein paar Seiten lesen");
    }
    y += 3;
  }

  if (total.pages == 0 && size == 0) {
    row(u8g2_font_helvR08_te, "Noch nichts gelesen.");
  } else {
    row(u8g2_font_helvR08_te, "Gesamt: " + String(total.pages) + " Seiten in " + statsDuration(total.seconds));
    String last = "Beendet: " + String(total.finished) + (total.finished == 1 ? " Buch" : " B\xC3\xBC" "cher");
    if (total.seconds >= STATS_MIN_ESTIMATE_S) {
      last += ", Tempo: " + String((uint32_t)((uint64_t)total.pages * 3600 / total.seconds)) + " Seiten/h";
    }
    row(u8g2_font_helvR08_te, last);
  }

  drawCenteredLegend("1x: weiter   3x: Apps", SCREEN_H - 2);
  u8g2.setFont(MAIN_FONT);
  display.update();
}

static void handleModeStats() {
  if (btns.shortClick || btns.doubleClick || btns.longClick) enterPlanet();
}

// ============================================================================
//  Pig (dice game, 2-4 players or against the device)
//  - short = roll, double = bank the pot, long = new game (asks first)
//  - triple = Apps list; the game is kept
//  There is no extra "pass the device" step: a short click always rolls for
//  the player named in the banner.
// ============================================================================
static String pigName(int player) {
  if (g_pig.vsPala) return player == 0 ? "Du" : "Pala";
  return String("Spieler ") + String(player + 1);
}

static bool pigPalaTurn() {
  return g_pig.phase == PIG_PLAY && g_pig.vsPala && g_pig.current == 1;
}

static void savePig() {
  if (g_pig.phase == PIG_PLAY) prefs.putBytes("pig_game", &g_pig, sizeof(g_pig));
  else if (prefs.isKey("pig_game")) prefs.remove("pig_game");
}

static bool loadPig() {
  if (!prefs.isKey("pig_game")) return false;
  PigGame g;
  if (prefs.getBytes("pig_game", &g, sizeof(g)) != sizeof(g)) return false;
  if (g.phase != PIG_PLAY || g.players < 2 || g.players > 4 || g.current >= g.players ||
      g.eventPlayer >= g.players || g.die > 6) return false;
  g_pig = g;
  return true;
}

static void drawInvertedText(const uint8_t* font, int x, int baseline, const String& text) {
  u8g2.setFont(font);
  u8g2.setForegroundColor(0);
  u8g2.setBackgroundColor(1);
  u8g2.setCursor(x, baseline);
  u8g2.print(text.c_str());
  u8g2.setForegroundColor(1);
  u8g2.setBackgroundColor(0);
}

static void drawPigSetup() {
  drawSectionHeader("Pig", true);
  static const char* const options[] = {"Gegen Pala", "2 Spieler", "3 Spieler", "4 Spieler"};
  for (int i = 0; i < 4; i++) {
    int y = 28 + i * 19;
    if (i == g_pigOption) {
      gfx.fillRoundRect(4, y, 92, 17, 3, 1);
      drawInvertedText(u8g2_font_helvB08_te, 12, y + 12, options[i]);
    } else {
      gfx.drawRoundRect(4, y, 92, 17, 3, 1);
      u8g2.setFont(u8g2_font_helvR08_te);
      u8g2.setCursor(12, y + 12);
      u8g2.print(options[i]);
    }
  }
  static const char* const rules[] = {"Würfle, so oft du willst,", "und sammle Punkte im Topf.",
                                      "Rechtzeitig sichern:", "Bei einer 1 ist er weg!",
                                      "Wer zuerst 100 hat, siegt."};
  u8g2.setFont(u8g2_font_helvR08_te);
  for (int i = 0; i < 5; i++) {
    u8g2.setCursor(106, 40 + i * 14);
    u8g2.print(rules[i]);
  }
  drawCenteredLegend("1x: ändern   2x: Start   3x: Apps", SCREEN_H - 2);
}

static void drawPigBoard() {
  // The header names the player whose turn it is.
  String turn = (g_pig.vsPala && g_pig.current == 0) ? String("Du bist dran")
                                                     : pigName(g_pig.current) + " ist dran";
  drawSectionHeader(turn.c_str(), true);

  if (g_pig.die > 0) {
    drawDie(6, 26, 66, g_pig.die);
  } else {
    gfx.drawRoundRect(6, 26, 66, 66, 11, 1);
    u8g2.setFont(u8g2_font_logisoso28_tf);
    u8g2.setCursor(39 - u8g2.getUTF8Width("?") / 2, 73);
    u8g2.print("?");
  }

  // Pot
  const int potCx = 109;
  u8g2.setFont(u8g2_font_helvB08_te);
  u8g2.setCursor(potCx - u8g2.getUTF8Width("Topf") / 2, 38);
  u8g2.print("Topf");
  String pot = String((int)g_pig.pot);
  u8g2.setFont(u8g2_font_logisoso28_tf);
  u8g2.setCursor(potCx - u8g2.getUTF8Width(pot.c_str()) / 2, 77);
  u8g2.print(pot.c_str());

  // Scores with a small progress bar towards the goal
  const int px = 146, pw = 100;
  const int rowH = g_pig.players == 2 ? 34 : g_pig.players == 3 ? 23 : 17;
  for (int i = 0; i < g_pig.players; i++) {
    int y = 25 + i * rowH;
    int h = rowH - 2;
    bool active = (i == g_pig.current);
    if (active) gfx.fillRoundRect(px, y, pw, h, 3, 1);
    else gfx.drawRoundRect(px, y, pw, h, 3, 1);
    int color = active ? 0 : 1;
    int baseline = y + (h - 4) / 2 + 5;
    String score = String((int)g_pig.scores[i]);
    u8g2.setForegroundColor(color);
    u8g2.setBackgroundColor(1 - color);
    u8g2.setFont(u8g2_font_helvB08_te);
    u8g2.setCursor(px + 6, baseline);
    u8g2.print(pigName(i).c_str());
    u8g2.setCursor(px + pw - 6 - u8g2.getUTF8Width(score.c_str()), baseline);
    u8g2.print(score.c_str());
    u8g2.setForegroundColor(1);
    u8g2.setBackgroundColor(0);
    gfx.fillRect(px + 6, y + h - 3, (pw - 12) * min((int)g_pig.scores[i], PIG_GOAL) / PIG_GOAL, 2, color);
  }

  // What just happened
  String info;
  if (g_pig.event == PIG_EV_BUST) {
    info = pigName(g_pig.eventPlayer) + ": Eine 1! ";
    if (g_pig.eventPoints == 0) info += "Nichts verloren.";
    else info += String((int)g_pig.eventPoints) + (g_pig.eventPoints == 1 ? " Punkt weg." : " Punkte weg.");
  } else if (g_pig.event == PIG_EV_BANK) {
    info = pigName(g_pig.eventPlayer) + ": " + String((int)g_pig.eventPoints) + " Punkte gesichert.";
  } else if (g_pig.pot > 0) {
    info = String("Gesichert wären es ") + String((int)(g_pig.scores[g_pig.current] + g_pig.pot)) + ".";
  } else {
    info = "Los geht's!";
  }
  drawCenteredText(u8g2_font_helvB08_te, info.c_str(), 106);
  drawCenteredLegend(pigPalaTurn() ? "Pala würfelt ..." : "1x: würfeln   2x: sichern   halten: neues Spiel",
                   SCREEN_H - 2);
}

static void drawPigOver() {
  drawSectionHeader("Pig", true);
  String title = (g_pig.vsPala && g_pig.current == 0) ? String("Du gewinnst!")
                                                      : pigName(g_pig.current) + " gewinnt!";
  drawCenteredText(u8g2_font_helvB18_te, title.c_str(), 45);

  // Final ranking
  int order[4] = {0, 1, 2, 3};
  for (int i = 0; i < g_pig.players; i++) {
    for (int k = i + 1; k < g_pig.players; k++) {
      if (g_pig.scores[order[k]] > g_pig.scores[order[i]]) { int t = order[i]; order[i] = order[k]; order[k] = t; }
    }
  }
  for (int i = 0; i < g_pig.players; i++) {
    int y = 63 + i * 15;
    String score = String((int)g_pig.scores[order[i]]);
    u8g2.setFont(i == 0 ? u8g2_font_helvB10_te : u8g2_font_helvR10_te);
    u8g2.setCursor(65, y);
    u8g2.print((String(i + 1) + ".  " + pigName(order[i])).c_str());
    u8g2.setCursor(185 - u8g2.getUTF8Width(score.c_str()), y);
    u8g2.print(score.c_str());
  }
  drawCenteredLegend("1x: Revanche   2x: Spielerzahl   3x: Apps", SCREEN_H - 2);
}

static void drawPig() {
  prepareMenuFrame();
  if (g_pig.phase == PIG_SETUP) drawPigSetup();
  else if (g_pig.phase == PIG_PLAY) drawPigBoard();
  else drawPigOver();
  u8g2.setFont(MAIN_FONT);
  display.update();
  g_pigNextMs = millis() + PIG_PALA_DELAY_MS;
}

static void startPig(int starter) {
  g_pig = PigGame();
  g_pig.phase = PIG_PLAY;
  g_pig.vsPala = g_pigOption == 0 ? 1 : 0;
  g_pig.players = g_pigOption == 0 ? 2 : g_pigOption + 1;
  g_pig.starter = starter % g_pig.players;
  g_pig.current = g_pig.starter;
  drawPig();
}

static void pigEndTurn(PigEvent event) {
  g_pig.event = event;
  g_pig.eventPlayer = g_pig.current;
  g_pig.eventPoints = g_pig.pot;
  g_pig.pot = 0;
  g_pig.current = (g_pig.current + 1) % g_pig.players;
}

static void pigRoll() {
  g_pig.event = PIG_EV_NONE;
  g_pig.die = (uint8_t)(randomBelow(6) + 1);
  if (g_pig.die == 1) {
    pigEndTurn(PIG_EV_BUST);
  } else {
    g_pig.pot += g_pig.die;
    if (g_pig.scores[g_pig.current] + g_pig.pot >= PIG_GOAL) {   // no need to bank the winning roll
      g_pig.scores[g_pig.current] += g_pig.pot;
      g_pig.pot = 0;
      g_pig.phase = PIG_OVER;
      savePig();
    }
  }
  drawPig();
}

static void pigBank() {
  if (g_pig.pot == 0) return;
  g_pig.scores[g_pig.current] += g_pig.pot;
  pigEndTurn(PIG_EV_BANK);
  drawPig();
}

// "End race or keep pace" strategy (Neller & Presser), close to optimal play.
static bool pigPalaWantsRoll() {
  int own = g_pig.scores[1], other = g_pig.scores[0];
  if (g_pig.pot == 0 || own >= 71 || other >= 71) return true;
  return g_pig.pot < 21 + (other - own) / 8;
}

static void enterPig() {
  mode = MODE_PIG;
  if (g_pig.phase != PIG_PLAY && !loadPig()) {
    g_pig = PigGame();
    g_pigOption = constrain((int)prefs.getInt("cfg_pig", 1), 0, 3);
  } else {
    g_pigOption = g_pig.vsPala ? 0 : g_pig.players - 1;
  }
  drawPig();
}

static void handleModePig() {
  if (g_pig.phase == PIG_SETUP) {
    if (btns.shortClick) {
      g_pigOption = (g_pigOption + 1) % 4;
      drawPig();
    } else if (btns.doubleClick) {
      prefs.putInt("cfg_pig", g_pigOption);
      startPig(0);
    }
    return;
  }

  if (g_pig.phase == PIG_OVER) {
    if (btns.shortClick) {
      startPig(g_pig.starter + 1);
    } else if (btns.doubleClick || btns.longClick) {
      g_pig.phase = PIG_SETUP;
      drawPig();
    }
    return;
  }

  if (btns.longClick) {
    if (runChoiceDialog("Neues Spiel?", "Das laufende Spiel wird beendet.", "", "Neues Spiel", "Weiterspielen")) {
      g_pig.phase = PIG_SETUP;
      savePig();
    }
    drawPig();
  } else if (pigPalaTurn()) {
    if ((int32_t)(millis() - g_pigNextMs) >= 0) {
      markUserActivity();   // don't fall asleep in the middle of its turn
      if (pigPalaWantsRoll()) pigRoll();
      else pigBank();
    }
  } else if (btns.shortClick) {
    pigRoll();
  } else if (btns.doubleClick) {
    pigBank();
  }
}

// ============================================================================
//  Reading planet (artwork and idea: github.com/philippheldt/feedbackplanet)
//  One planet for everything that was read, one building site per book. A site
//  grows with the reading progress: a building in five stages, trees, a bush.
//  The reader picks each of them from three proposals, right while reading.
//  - short = turn, double = statistics (or choose what is still open),
//    long = use as lock screen (on/off)
// ============================================================================
static void loadPlanet() {
  if (g_planet.loaded) return;
  g_planet.loaded = true;
  for (int w = 1; w < PLANET_MAX_WORLDS; w++) g_planet.extra.worlds[w] = PLANET_OPEN;
  // Left over from the first version, which had one planet per book
  if (prefs.isKey("planet")) {
    prefs.remove("planet");
    prefs.remove("planet_t");
    prefs.remove("planet_id");
    prefs.remove("planet_n");
  }
  if (!FS.exists(PLANET_FILE)) return;
  File f = FS.open(PLANET_FILE, "r");
  if (!f) return;
  PlanetHeader head;
  PlanetExtra extra = g_planet.extra;
  bool ok = f.read((uint8_t*)&head, sizeof(head)) == sizeof(head) && head.count <= PLANET_MAX_SITES;
  const bool v1 = head.magic == PLANET_MAGIC_V1;
  const bool old = v1 || head.magic == PLANET_MAGIC_V2;
  ok = ok && (old || head.magic == PlanetHeader().magic);
  if (ok && !old) ok = f.read((uint8_t*)&extra, sizeof(extra)) == sizeof(extra);
  const size_t siteSize = old ? PLANET_SITE_V2_SIZE : sizeof(PlanetSite);
  for (int i = 0; ok && i < head.count; i++) {
    g_planet.sites[i] = PlanetSite();
    ok = (size_t)f.read((uint8_t*)&g_planet.sites[i], siteSize) == siteSize;
  }
  f.close();
  if (!ok) return;
  if (head.last >= head.count) head.last = 0;
  if (extra.news > PLANET_FINDS) extra.news = 0;
  for (uint8_t& find : extra.queue) if (find > PLANET_FINDS) find = 0;
  for (int w = 0; w < PLANET_MAX_WORLDS; w++) {
    if (extra.worlds[w] < WORLD_STYLES) continue;
    // Worlds that were started before there were styles
    extra.worlds[w] = old && w * PLANET_WORLD_SITES < head.count ? w % WORLD_STYLES : PLANET_OPEN;
  }
  for (int i = 0; i < head.count; i++) {
    PlanetSite& site = g_planet.sites[i];
    if (v1) site.damage = site.repair = site.repaired = site.reserved = 0;
    site.title[sizeof(site.title) - 1] = 0;
    setPlanetTitle(site, prettyTitle(site.title));   // sites from before hyphens became spaces
    site.damage = min(site.damage, (uint8_t)PLANET_MAX_DAMAGE);
    site.permille = min(site.permille, (uint16_t)1000);
    if (site.building >= PLANET_BUILDINGS) site.building = PLANET_OPEN;
    for (int k = 0; k < 4; k++) {
      if (site.green[k] >= (k == UNIT_BUSH ? PLANET_BUSHES : PLANET_TREES)) site.green[k] = PLANET_OPEN;
      if (site.finds[k] > PLANET_FINDS) site.finds[k] = 0;
    }
    if (site.built == 0) site.built = site.damage > 0 ? max((uint8_t)1, site.shown) : planetUnits(site);
  }
  head.magic = PlanetHeader().magic;
  g_planet.head = head;
  g_planet.extra = extra;
}

// Written to a second file first, so that an empty battery can't destroy the planet.
static void savePlanet() {
  File f = FS.open("/planet.tmp", "w");
  if (!f) return;
  size_t bytes = g_planet.head.count * sizeof(PlanetSite);
  bool ok = f.write((const uint8_t*)&g_planet.head, sizeof(PlanetHeader)) == sizeof(PlanetHeader) &&
            f.write((const uint8_t*)&g_planet.extra, sizeof(PlanetExtra)) == sizeof(PlanetExtra) &&
            (bytes == 0 || f.write((const uint8_t*)g_planet.sites, bytes) == bytes);
  f.close();
  if (ok) FS.rename("/planet.tmp", PLANET_FILE);
  else FS.remove("/planet.tmp");
}

static uint32_t planetBookHash(const String& bookKey) {
  return (uint32_t)strtoul(bookKey.c_str() + 2, nullptr, 16);   // "b_xxxxxxxx"
}

static int findPlanetSite(const String& bookKey) {
  loadPlanet();
  if (bookKey.length() == 0) return -1;
  uint32_t book = planetBookHash(bookKey);
  for (int i = 0; i < g_planet.head.count; i++) {
    if (g_planet.sites[i].book == book) return i;
  }
  return -1;
}

static void setPlanetTitle(PlanetSite& site, const String& title) {
  String text = title.substring(0, sizeof(site.title) - 1);
  text = text.substring(0, utf8CompletePrefixLen(text));
  memset(site.title, 0, sizeof(site.title));
  memcpy(site.title, text.c_str(), text.length());
}

static void renamePlanetSite(const String& oldKey, const String& newKey, const String& title) {
  int i = findPlanetSite(oldKey);
  if (i < 0) return;
  g_planet.sites[i].book = planetBookHash(newKey);
  setPlanetTitle(g_planet.sites[i], title);
  savePlanet();
}

// Articles and texts the reader has excluded don't count as books.
static bool planetCounts(const String& bookKey, uint32_t size) {
  if (planActive() && bookKey == g_plan.bookKey) return false;   // has its own rules
  return size >= PLANET_MIN_BOOK_BYTES && prefs.getInt((bookKey + "_n").c_str(), 0) != 1;
}

// ---- Daily goal and finds ----------------------------------------------------
// There is no calendar on the device, only a clock that runs since the last
// power loss. A new day begins when the last one started 18 hours ago.
static uint32_t planetSinceDay() {
  PlanetExtra& x = g_planet.extra;
  uint32_t now = (uint32_t)time(nullptr);
  if (x.dayStart > now) x.dayStart = max((uint32_t)1, now);   // the clock was reset
  return now - x.dayStart;
}

static bool planetIsNewDay() {
  return g_planet.extra.dayStart == 0 || planetSinceDay() >= PLANET_DAY_S;
}

static int planetSeries() {
  return g_planet.extra.dayStart != 0 && planetSinceDay() < PLANET_SERIES_S ? g_planet.extra.series : 0;
}

static int planetPagesToday() {
  return planetIsNewDay() ? 0 : g_planet.extra.dayPages;
}

static_assert(PLANET_FINDS <= (int)sizeof(PlanetExtra::finds), "changing the size needs a new file version");

static int planetFindsKnown() {
  int known = 0;
  for (int i = 0; i < PLANET_FINDS; i++) if (g_planet.extra.finds[i] > 0) known++;
  return known;
}

// A surprise: mostly common things, and preferably something new.
static void addPlanetFind(int siteIndex, bool special) {
  PlanetExtra& x = g_planet.extra;
  const int roll = randomBelow(100);
  int from = 0, to = PLANET_FIND_RARE;
  if (roll < (special ? 15 : 3)) { from = PLANET_FIND_LEGENDARY; to = PLANET_FINDS; }
  else if (special || roll < 25) { from = PLANET_FIND_RARE; to = PLANET_FIND_LEGENDARY; }
  int find = from + randomBelow(to - from);
  if (x.finds[find] > 0 && randomBelow(2) != 0) {
    for (int k = 1; k < to - from; k++) {
      int other = from + (find - from + k) % (to - from);
      if (x.finds[other] == 0) { find = other; break; }
    }
  }
  if (x.finds[find] < 255) x.finds[find]++;
  if (x.news == 0) {
    x.news = find + 1;
    x.newsDaily = special ? 1 : 0;
  } else {
    // If nobody looks for a long time, the rest is only in the album
    for (uint8_t& waiting : x.queue) {
      if (waiting != 0) continue;
      waiting = find + 1;
      break;
    }
  }
  if (siteIndex < 0) return;
  for (int k = 0; k < 3; k++) {
    if (g_planet.sites[siteIndex].finds[k] == 0) {
      g_planet.sites[siteIndex].finds[k] = find + 1;
      break;
    }
  }
}

static void countPlanetPages(int siteIndex, int pages) {
  PlanetExtra& x = g_planet.extra;
  if (planetIsNewDay()) {
    if (x.dayStart == 0 || planetSinceDay() >= PLANET_SERIES_S) x.series = 0;
    x.dayStart = max((uint32_t)1, (uint32_t)time(nullptr));
    x.dayPages = 0;
    x.dayDone = 0;
  }
  x.dayPages = min(60000, x.dayPages + pages);
  x.findLeft = x.findLeft > pages ? x.findLeft - pages : 0;
  bool reward = false;
  if (!x.dayDone && x.dayPages >= PLANET_DAY_PAGES) {
    x.dayDone = 1;
    x.series++;
    reward = x.series % PLANET_FIND_SERIES == 0;
  }
  if (reward) {
    addPlanetFind(siteIndex, true);
  } else if (x.findLeft == 0) {
    x.findLeft = PLANET_FIND_EVERY + randomBelow(41);
    addPlanetFind(siteIndex, false);
  }
}

// Seconds since something was read. The clock runs through deep sleep; after a
// power loss it starts at zero again, then the time counts from now on.
static uint32_t planetIdleSeconds() {
  uint32_t now = (uint32_t)time(nullptr);
  uint32_t last = prefs.getUInt("planet_read", 0);
  if (!prefs.isKey("planet_read") || last > now) {
    prefs.putUInt("planet_read", now);
    return 0;
  }
  return now - last;
}

// Without reading for some days, all unfinished buildings fall into disrepair.
static void decayPlanet() {
  loadPlanet();
  uint32_t idle = planetIdleSeconds();
  int level = 0;
  while (level < PLANET_MAX_DAMAGE && idle >= PLANET_DECAY_DAYS[level] * 86400UL) level++;
  bool changed = false;
  for (int i = 0; i < g_planet.head.count; i++) {
    PlanetSite& site = g_planet.sites[i];
    if (site.plan || site.permille >= 1000 || site.building == PLANET_OPEN || site.damage >= level) continue;
    site.damage = level;
    site.repair = 0;
    site.repaired = 0;
    changed = true;
  }
  if (decayPlanSites()) changed = true;
  if (changed) savePlanet();
}

// On unless switched off in the app; then /sleep.bin or the logo is shown.
static bool planetLockScreenOn() {
  return prefs.getInt("cfg_planet", 1) == 1;
}

// When the lock screen has to be drawn again because of the next damage level; 0 = never.
static uint32_t planetSecondsToDecay() {
  if (!planetLockScreenOn()) return 0;
  loadPlanet();
  if (g_planet.head.count == 0) return 0;
  const PlanetSite& site = g_planet.sites[g_planet.head.last];
  if (site.permille >= 1000 || site.building == PLANET_OPEN) return 0;
  if (site.plan) return planSecondsToDecay(site);
  uint32_t idle = planetIdleSeconds();
  for (int level = site.damage; level < PLANET_MAX_DAMAGE; level++) {
    uint32_t due = PLANET_DECAY_DAYS[level] * 86400UL;
    if (idle < due) return due - idle + 60;
  }
  return 0;
}

static void choosePlanetOpen(int i, int units);

// Reading any book renovates all buildings at once, so nobody has to go through
// every book after a break. Only the open book announces it.
static void repairPlanet(int current, int pagesRead) {
  for (int i = 0; i < g_planet.head.count; i++) {
    PlanetSite& site = g_planet.sites[i];
    if (site.damage == 0 || site.plan) continue;
    int pages = site.repair + pagesRead;
    while (site.damage > 0 && pages >= PLANET_REPAIR_PAGES) {
      pages -= PLANET_REPAIR_PAGES;
      site.damage--;
      site.repaired = i == current ? 1 : 0;
    }
    site.repair = site.damage > 0 ? pages : 0;
  }
}

// Called by statsFlush() while the book is still open.
static void updatePlanet() {
  if (g_stats.pages > 0) {
    decayPlanet();
    prefs.putUInt("planet_read", (uint32_t)time(nullptr));
  }
  uint32_t size = g_reader.file ? (uint32_t)g_reader.file.size() : 0;
  if (!planetCounts(g_reader.currentBookKey, size)) return;

  BookStats book = loadBookStats(g_reader.currentBookKey);
  int i = findPlanetSite(g_reader.currentBookKey);
  bool changed = false;
  if (i < 0) {
    if (book.bytes < PLANET_MIN_READ_BYTES || g_planet.head.count >= PLANET_MAX_SITES) {
      if (g_stats.pages > 0) {
        repairPlanet(-1, g_stats.pages);
        countPlanetPages(-1, g_stats.pages);
        savePlanet();
      }
      return;
    }
    i = g_planet.head.count++;
    g_planet.sites[i] = PlanetSite();
    g_planet.sites[i].book = planetBookHash(g_reader.currentBookKey);
    setPlanetTitle(g_planet.sites[i], bookDisplayName(g_reader.currentBookPath));
    changed = true;
  }

  PlanetSite& site = g_planet.sites[i];
  site.sizeKb = min(size / 1024, (uint32_t)65535);
  if (g_stats.pages > 0) {
    uint32_t perPage = min(g_stats.bytes / g_stats.pages, (uint32_t)10000);
    uint32_t average = g_planet.extra.pageBytes;
    g_planet.extra.pageBytes = average == 0 ? perPage : (average * 3 + perPage) / 4;
    countPlanetPages(i, g_stats.pages);
    changed = true;
  }
  uint32_t furthest = min(g_stats.furthest, size);
  uint16_t permille = book.finished ? 1000 : (uint16_t)min((uint64_t)999, (uint64_t)furthest * 1000 / size);
  if (permille > site.permille) {
    site.permille = permille;
    changed = true;
  }
  if (book.finished) {
    if (site.damage > 0) changed = true;
    site.damage = site.repair = site.repaired = 0;
  }
  if (g_stats.pages > 0) repairPlanet(i, g_stats.pages);   // saved below, the page count has changed
  if (site.damage == 0 && site.built != planetUnits(site)) {
    const int before = site.built;
    site.built = planetUnits(site);
    changed = true;
    if (before > 0 && !book.finished) choosePlanetOpen(i, before);
  }
  if (g_planet.head.last != i) {
    g_planet.head.last = i;
    changed = true;
  }
  if (changed) savePlanet();
}

static uint32_t planetHash(uint32_t seed, uint32_t n) {
  uint32_t h = seed ^ (n * 2654435761UL);
  h ^= h >> 15;
  h *= 2246822519UL;
  h ^= h >> 13;
  return h;
}

// Unit u of a site: building stages alternate with greenery.
static PlanetUnit planetUnitType(int u) {
  static const PlanetUnit types[PLANET_UNITS_PER_SITE] = {UNIT_STAGE, UNIT_BUSH, UNIT_STAGE, UNIT_TREE_LEFT, UNIT_STAGE,
                                                          UNIT_TREE_RIGHT, UNIT_STAGE, UNIT_TREE_BETWEEN, UNIT_STAGE};
  return types[u];
}

// The first unit is there from the start, the last one when the book is finished.
static int planetUnits(const PlanetSite& site) {
  int units = 1 + (int)site.permille * (PLANET_UNITS_PER_SITE - 1) / 1000;
  if (site.damage > 0 && site.built > 0) units = min(units, (int)site.built);   // no progress on a ruin
  return units;
}

static int planetStage(const PlanetSite& site) {
  int stage = 0;
  for (int u = 0; u < planetUnits(site); u++) if (planetUnitType(u) == UNIT_STAGE) stage++;
  return stage;
}

// The next thing the reader can choose for this site, -1 if there is none.
static int planetOpenSlot(const PlanetSite& site, uint8_t skipped) {
  if (site.building == PLANET_OPEN) return (skipped & (1 << UNIT_STAGE)) ? -1 : UNIT_STAGE;
  if (site.damage > 0) return -1;
  for (int u = 0; u < planetUnits(site); u++) {
    int type = planetUnitType(u);
    if (type != UNIT_STAGE && site.green[type] == PLANET_OPEN && !(skipped & (1 << type))) return type;
  }
  return -1;
}

// Like planetOpenSlot(), but a new world has to be chosen first.
static int planetOpenChoice(int i, uint8_t skipped) {
  if (i >= g_planet.head.count) return -1;
  if (g_planet.extra.worlds[i / PLANET_WORLD_SITES] == PLANET_OPEN && !(skipped & (1 << UNIT_WORLD))) return UNIT_WORLD;
  return planetOpenSlot(g_planet.sites[i], skipped);
}

static const char* planetWorldName(int style) {
  static const char* const names[WORLD_STYLES] = {"Grüne Welt", "Winterwelt", "Wüstenwelt", "Meereswelt", "Mondwelt", "Nachtwelt"};
  return names[style < WORLD_STYLES ? style : WORLD_GREEN];
}

static int planetWorldDisc(int style) {
  static const uint8_t discs[WORLD_STYLES] = {0, 4, 3, 2, 1, 0};
  return PLANET_DISCS_AT + discs[style < WORLD_STYLES ? style : WORLD_GREEN];
}

static int planetWorldCount() {
  return max(1, (g_planet.head.count + PLANET_WORLD_SITES - 1) / PLANET_WORLD_SITES);
}

// Books of a world: started and finished ones
static void planetWorldBooks(int world, int& started, int& finished) {
  started = finished = 0;
  for (int i = world * PLANET_WORLD_SITES; i < min((int)g_planet.head.count, (world + 1) * PLANET_WORLD_SITES); i++) {
    started++;
    if (g_planet.sites[i].permille >= 1000) finished++;
  }
}

// What makes you want to read on: "Noch 12 Seiten bis Stufe 3"
static String planetNextStep(const PlanetSite& site) {
  if (site.permille >= 1000 || site.sizeKb == 0 || g_planet.extra.pageBytes == 0) return "";
  int units = 1 + (int)site.permille * (PLANET_UNITS_PER_SITE - 1) / 1000;
  int due = (units * 1000 + PLANET_UNITS_PER_SITE - 2) / (PLANET_UNITS_PER_SITE - 1);
  uint32_t bytes = (uint32_t)(due - site.permille) * site.sizeKb * 128 / 125;
  uint32_t pages = max((uint32_t)1, (bytes + g_planet.extra.pageBytes - 1) / g_planet.extra.pageBytes);
  String text = pages == 1 ? String("Noch 1 Seite ") : "Noch " + String(pages) + " Seiten ";
  if (units >= PLANET_UNITS_PER_SITE - 1) return text + "bis zum Einzug";
  PlanetUnit type = planetUnitType(units);
  if (type == UNIT_BUSH) return text + "bis zur Pflanze";
  if (type != UNIT_STAGE) return text + "bis zum Baum";
  int stage = 1;
  for (int u = 0; u < units; u++) if (planetUnitType(u) == UNIT_STAGE) stage++;
  return text + "bis Stufe " + String(stage);
}

static String planetOptionName(int slot, int option) {
  if (slot == UNIT_WORLD) return planetWorldName(option);
  if (slot == UNIT_STAGE) return PLANET_BUILDING_NAMES[option];
  return slot == UNIT_BUSH ? PLANET_BUSH_NAMES[option] : PLANET_TREE_NAMES[option];
}

// quarter = additional turns by 90 degrees around the centre
static void drawPlanetSprite(int index, int cx, int cy, int quarter = 0) {
  PlanetSprite sp;
  memcpy_P(&sp, &planetSprites[index], sizeof(sp));
  const uint8_t* ink = planetSpriteData + sp.offset;
  const int stride = (sp.w + 7) / 8;
  const uint8_t* mask = ink + stride * sp.h;
  // On a night sky everything gets a light rim first
  for (int pass = g_planetInk ? 1 : 0; pass < 2; pass++) {
    for (int y = 0; y < sp.h; y++) {
      for (int x = 0; x < sp.w; x++) {
        int at = y * stride + x / 8;
        uint8_t bit = 0x80 >> (x % 8);
        if (!(pgm_read_byte(mask + at) & bit)) continue;
        int px = sp.dx + x, py = sp.dy + y;
        for (int q = 0; q < quarter; q++) {
          int t = px;
          px = -py - 1;
          py = t;
        }
        px += cx;
        py += cy;
        if (pass == 0) {
          gfx.drawFastHLine(px - 1, py, 3, 0);
          gfx.drawFastVLine(px, py - 1, 3, 0);
        } else {
          gfx.drawPixel(px, py, (pgm_read_byte(ink + at) & bit) ? 1 : 0);
        }
      }
    }
  }
}

static void drawPlanetTree(int tree, int angle, int cx, int cy) {
  for (int i = 0; i < PLANET_TREE_ANGLE_COUNT; i++) {
    if (PLANET_TREE_ANGLES[i] == angle) {
      drawPlanetSprite(PLANET_TREES_AT + tree * PLANET_TREE_ANGLE_COUNT + i, cx, cy);
      return;
    }
  }
}

// Point u to the right and v above the ground of a site that is turned by angle.
static void planetPoint(int angle, float u, float v, int cx, int cy, int& x, int& y) {
  float a = angle * DEG_TO_RAD;
  x = cx + (int)roundf(u * cosf(a) + (PLANET_RADIUS + v) * sinf(a));
  y = cy + (int)roundf(u * sinf(a) - (PLANET_RADIUS + v) * cosf(a));
}

static void drawPlanetLine(int angle, float u0, float v0, float u1, float v1, int cx, int cy) {
  int x0, y0, x1, y1;
  planetPoint(angle, u0, v0, cx, cy, x0, y0);
  planetPoint(angle, u1, v1, cx, cy, x1, y1);
  gfx.drawLine(x0, y0, x1, y1, g_planetInk);
  gfx.drawLine(x0 + 1, y0, x1 + 1, y1, g_planetInk);
}

static void drawBareTree(int angle, int cx, int cy) {
  static const int8_t lines[][4] = {{0, -2, 0, 23}, {0, 9, -7, 17}, {0, 12, 7, 20}, {0, 17, -4, 24}, {-4, 13, -8, 13}, {4, 17, 8, 15}};
  for (const auto& l : lines) drawPlanetLine(angle, l[0], l[1], l[2], l[3], cx, cy);
}

// Zigzag between -1 and 1
static float planetZigzag(float at, float period) {
  float f = at / period;
  f -= floorf(f);
  return f < 0.5f ? 4 * f - 1 : 3 - 4 * f;
}

// Ruins are not separate pictures: the finished sprite gets cracks, holes, a
// broken top and boards, depending on the damage level.
static void drawDamagedBuilding(int index, int angle, int damage, uint32_t seed, int cx, int cy) {
  PlanetSprite sp;
  memcpy_P(&sp, &planetSprites[index], sizeof(sp));
  const uint8_t* ink = planetSpriteData + sp.offset;
  const int stride = (sp.w + 7) / 8;
  const uint8_t* mask = ink + stride * sp.h;
  const float c = cosf(angle * DEG_TO_RAD), s = sinf(angle * DEG_TO_RAD);
  auto isSet = [&](const uint8_t* bits, int x, int y) {
    return (pgm_read_byte(bits + y * stride + x / 8) & (0x80 >> (x % 8))) != 0;
  };
  auto uOf = [&](int x, int y) { return (sp.dx + x) * c + (sp.dy + y) * s; };
  auto vOf = [&](int x, int y) { return (sp.dx + x) * s - (sp.dy + y) * c - PLANET_RADIUS; };

  float left = 99, right = -99, height = 0;
  for (int y = 0; y < sp.h; y++) {
    for (int x = 0; x < sp.w; x++) {
      if (!isSet(mask, x, y)) continue;
      left = min(left, uOf(x, y));
      right = max(right, uOf(x, y));
      height = max(height, vOf(x, y));
    }
  }
  const float width = right - left;
  const float mid = (left + right) / 2;
  const float side = (planetHash(seed, 1) & 1) ? 1 : -1;   // which side suffers more
  const bool big = height > 18;

  static const float lost[] = {0, 0.06f, 0.2f, 0.36f};
  const float cut = height * (1 - (big ? lost[damage] : 0));
  const float slope = big ? height * 0.09f * damage : 0;
  const float boardW = constrain(width * 0.16f, 4.0f, 7.0f), boardH = boardW * 0.8f;
  const float boardU = mid - side * width * 0.2f, boardV = max(boardH + 3, cut * 0.32f);
  const float holeR = damage >= 3 && big ? constrain(width * 0.13f, 3.5f, 6.5f) : 0;
  const float holeU = mid + side * width * 0.17f, holeV = cut * 0.36f;
  const int cracks = damage >= 3 && width > 30 ? 2 : 1;

  for (int y = 0; y < sp.h; y++) {
    for (int x = 0; x < sp.w; x++) {
      if (!isSet(mask, x, y)) continue;
      const float u = uOf(x, y), v = vOf(x, y);
      // Broken top: large teeth, lower on the weaker side
      const float top = cut - slope * 2 * side * (u - mid) / width + 0.05f * height * planetZigzag(u + 3, 9);
      if (big && v > top) continue;
      bool black = isSet(ink, x, y);
      if (big && damage >= 2 && top - v < 2.6f) black = true;

      // Bold cracks; the light rim keeps them visible on dark walls
      for (int i = 0; i < cracks; i++) {
        const float at = mid + side * width * (i == 0 ? 0.12f : -0.3f);
        const float from = big ? cut * (i == 0 ? 1.0f : 0.95f) : height;
        const float len = height * (i == 0 ? 0.3f + 0.1f * damage : 0.35f);
        if (v > from || v < from - len) continue;
        const float d = fabsf(u - at - 2.8f * planetZigzag(v, 11));
        const float thick = 0.5f + 0.9f * (v - from + len) / len;   // thins out downwards
        if (d < thick) black = true;
        else if (d < thick + 1.5f) black = false;
      }

      // Hole through which the sky can be seen
      if (holeR > 0) {
        const float du = u - holeU, dv = v - holeV;
        const float d = sqrtf(du * du + dv * dv) + 0.9f * planetZigzag(atan2f(dv, du), 1.26f);
        if (d < holeR) continue;
        if (d < holeR + 2) black = true;
      }

      // Window with two boards nailed across
      if (damage >= 2 && big) {
        const float du = fabsf(u - boardU), dv = fabsf(v - boardV);
        if (du < boardW && dv < boardH) black = fabsf(du * boardH - dv * boardW) > 1.4f * boardW;
        else if (du < boardW + 1.5f && dv < boardH + 1.5f) black = false;
      }
      gfx.drawPixel(cx + sp.dx + x, cy + sp.dy + y, black ? 1 : 0);
    }
  }

  // Rubble
  for (int i = 0; i < damage + 1; i++) {
    int x, y;
    planetPoint(angle, mid + side * (width / 2 + 3 + 4.5f * i), 1, cx, cy, x, y);
    const int r = i == 0 && damage > 1 ? 3 : 2;
    gfx.fillCircle(x, y - r + 1, r, g_planetInk);
    if (r > 2) gfx.fillRect(x - 1, y - r, 2, 2, !g_planetInk);
  }
  if (damage >= 3) {
    for (int k = -1; k <= 1; k++) drawPlanetLine(angle, mid - side * width * 0.3f, 0, mid - side * width * 0.3f + k * 4, 8 - abs(k) * 2, cx, cy);
  }
}

static void drawPlanetStar(int x, int y) {
  gfx.drawFastHLine(x - 1, y, 3, g_planetInk);
  gfx.drawFastVLine(x, y - 1, 3, g_planetInk);
}

static void drawPlanetSky(int world, int style) {
  static const int16_t skyPos[5][3] = {{28, 22, 2}, {196, 30, 6}, {66, 17, 12}, {226, 16, 20}, {172, 12, 30}};
  static const uint8_t stars[][2] = {{104, 6}, {8, 8}, {150, 24}, {45, 38}, {204, 8}, {92, 28}};
  int units = 0, finished = 0;
  for (int i = world * PLANET_WORLD_SITES; i < min((int)g_planet.head.count, (world + 1) * PLANET_WORLD_SITES); i++) {
    units += planetUnits(g_planet.sites[i]);
    if (g_planet.sites[i].permille >= 1000) finished++;
  }

  // Each world has its own weather
  if (style == WORLD_NIGHT || style == WORLD_MOON || style == WORLD_WINTER) {
    for (int i = 0; i < 34; i++) {
      uint32_t h = planetHash(world + 7, i);
      int x = h % SCREEN_W, y = (h >> 10) % 66;
      if (style == WORLD_WINTER ? i % 2 == 0 : i % 6 == 0) drawPlanetStar(x, y);
      else gfx.drawPixel(x, y, g_planetInk);
    }
  }
  if (style == WORLD_DESERT) {
    for (int i = 0; i < 12; i++) {
      float a = i * PI / 6;
      gfx.drawLine(226 + (int)(13 * cosf(a)), 18 + (int)(13 * sinf(a)), 226 + (int)(17 * cosf(a)), 18 + (int)(17 * sinf(a)), 1);
    }
    gfx.fillCircle(226, 18, 10, 1);
    gfx.fillCircle(226, 18, 8, 0);
  } else if (style == WORLD_NIGHT) {
    gfx.fillCircle(226, 18, 11, 0);
    gfx.fillCircle(221, 15, 10, 1);
  } else if (style == WORLD_MOON) {
    gfx.fillCircle(226, 18, 10, 1);
    gfx.fillCircle(226, 18, 8, 0);
    for (int k = 0; k < 3; k++) gfx.drawLine(209, 24 + k, 243, 11 + k, k == 1 ? 1 : 0);
    gfx.drawLine(209, 25, 243, 12, 1);
    gfx.drawLine(209, 26, 243, 13, 1);
  } else if (style == WORLD_SEA) {
    static const uint8_t gulls[][2] = {{110, 14}, {124, 22}, {150, 10}, {48, 44}, {212, 48}};
    for (const auto& g : gulls) {
      gfx.drawLine(g[0] - 5, g[1] - 3, g[0], g[1], 1);
      gfx.drawLine(g[0], g[1], g[0] + 5, g[1] - 3, 1);
    }
  }

  // The more is built, the more is going on up there; one star per finished book
  for (int i = 0; i < min(finished, 6); i++) drawPlanetStar(stars[i][0], stars[i][1]);
  for (int i = 0; i < 5; i++) {
    if (i == 3 && style != WORLD_GREEN && style != WORLD_WINTER && style != WORLD_SEA) continue;   // place is taken
    if (units >= skyPos[i][2]) drawPlanetSprite(PLANET_SKY_AT + i, skyPos[i][0], skyPos[i][1]);
  }
}

// White ball with an even 2 px outline. Two fillCircle() calls leave a line that
// gets thicker and thinner on the way round.
static void drawPlanetBall(int cx, int cy, int r) {
  for (int y = max(0, cy - r); y < min(SCREEN_H, cy + r); y++) {
    const float dy = y + 0.5f - cy;
    const int outer = (int)roundf(sqrtf(max(0.0f, r * r - dy * dy)));
    const float in = (r - 2) * (r - 2) - dy * dy;
    gfx.drawFastHLine(cx - outer, y, 2 * outer, 1);
    if (in > 0) {
      const int inner = (int)roundf(sqrtf(in));
      gfx.drawFastHLine(cx - inner, y, 2 * inner, 0);
    }
  }
}

// Hills behind the buildings
static void drawPlanetHills(int style, int cx, int cy) {
  if (style != WORLD_WINTER && style != WORLD_DESERT) return;
  static const int8_t hills[][3] = {{-34, 30, 10}, {-13, 34, 12}, {13, 30, 9}, {33, 36, 13}};
  for (const auto& hill : hills) {
    int x, y;
    planetPoint(hill[0], 0, hill[2] - hill[1], cx, cy, x, y);
    drawPlanetBall(x, y, hill[1]);
    if (style == WORLD_DESERT) {
      for (int k = 0; k < 40; k++) {
        uint32_t h = planetHash(hill[1] * 7 + hill[2], k);
        int dx = (int)(h % (2 * hill[1])) - hill[1], dy = -(int)((h >> 9) % hill[1]);
        if (dx * dx + dy * dy < (hill[1] - 4) * (hill[1] - 4)) gfx.drawPixel(x + dx, y + dy, 1);
      }
    }
  }
}

// Marks on the ground, above the text
static void drawPlanetGround(int style, int cx, int cy) {
  for (int angle = -36; angle <= 36; angle += 6) {
    int x, y;
    if (style == WORLD_SEA) {
      for (int row = 0; row < 2; row++) {
        planetPoint(angle + row * 3, 0, -7 - 5 * row, cx, cy, x, y);
        gfx.drawLine(x - 5, y + 1, x - 2, y - 1, 1);
        gfx.drawLine(x - 2, y - 1, x + 1, y + 1, 1);
        gfx.drawLine(x + 1, y + 1, x + 4, y - 1, 1);
      }
    } else if (style == WORLD_MOON && angle % 12 == 0) {
      planetPoint(angle + (angle % 24 == 0 ? 0 : 2), 0, -9, cx, cy, x, y);
      gfx.drawCircle(x, y, angle % 24 == 0 ? 4 : 2, 1);
    } else if (style == WORLD_DESERT || style == WORLD_NIGHT) {
      planetPoint(angle, 0, angle % 12 == 0 ? -8 : -11, cx, cy, x, y);
      gfx.drawFastHLine(x - 3, y, style == WORLD_NIGHT ? 2 : 5, 1);
    }
  }
}

// Site without a building yet: a sign with a question mark.
static void drawPlanetSign(int angle, int cx, int cy) {
  float a = angle * PI / 180.0f;
  int x = cx + (int)roundf(PLANET_RADIUS * sinf(a));
  int y = cy - (int)roundf(PLANET_RADIUS * cosf(a));
  gfx.fillRect(x - 1, y - 12, 3, 16, 1);
  gfx.fillRoundRect(x - 11, y - 32, 23, 21, 3, 1);
  gfx.fillRoundRect(x - 9, y - 30, 19, 17, 2, 0);
  u8g2.setFont(u8g2_font_helvB12_te);
  u8g2.setCursor(x - u8g2.getUTF8Width("?") / 2, y - 15);
  u8g2.print("?");
}

static void drawPlanetScene(int center) {
  const int cx = SCREEN_W / 2;
  const int cy = PLANET_TOP + PLANET_RADIUS;
  const int world = center / PLANET_WORLD_SITES;
  const uint8_t style = g_planet.extra.worlds[world];
  // Sites from two left to one right of the centre; nullptr = free plot
  const PlanetSite* at[4];
  for (int k = 0; k < 4; k++) {
    int i = world * PLANET_WORLD_SITES + (center + k - 2 + PLANET_WORLD_SITES) % PLANET_WORLD_SITES;
    at[k] = i < g_planet.head.count ? &g_planet.sites[i] : nullptr;
  }
  auto green = [&](int k, PlanetUnit type) -> int {
    if (!at[k] || at[k]->green[type] == PLANET_OPEN) return -1;
    return at[k]->green[type];
  };
  auto tree = [&](int k, PlanetUnit type, int angle) {
    if (at[k]->damage >= PLANET_MAX_DAMAGE) drawBareTree(angle, cx, cy);
    else drawPlanetTree(green(k, type), angle, cx, cy);
  };

  g_planetInk = style == WORLD_NIGHT ? 0 : 1;
  if (!g_planetInk) gfx.fillRect(0, 0, SCREEN_W, SCREEN_H, 1);
  drawPlanetSky(world, style);
  drawPlanetHills(style, cx, cy);
  // Back to front: trees, buildings, trees between the sites, planet, bushes
  for (int k = 1; k < 4; k++) {
    int angle = (k - 2) * PLANET_STEP;
    if (green(k, UNIT_TREE_LEFT) >= 0) tree(k, UNIT_TREE_LEFT, angle - 9);
    if (green(k, UNIT_TREE_RIGHT) >= 0) tree(k, UNIT_TREE_RIGHT, angle + 9);
  }
  for (int k = 1; k < 4; k++) {
    if (!at[k]) continue;
    if (at[k]->building == PLANET_OPEN) drawPlanetSign((k - 2) * PLANET_STEP, cx, cy);
    else {
      int sprite = at[k]->building * 15 + (planetStage(*at[k]) - 1) * 3 + k - 1;
      if (at[k]->damage > 0) drawDamagedBuilding(sprite, (k - 2) * PLANET_STEP, at[k]->damage, at[k]->book, cx, cy);
      else drawPlanetSprite(sprite, cx, cy);
    }
  }
  for (int k = 0; k < 4; k++) {
    if (green(k, UNIT_TREE_BETWEEN) >= 0) tree(k, UNIT_TREE_BETWEEN, (k - 2) * PLANET_STEP + 13);
  }
  drawPlanetBall(cx, cy, PLANET_RADIUS);
  drawPlanetGround(style, cx, cy);
  for (int k = 1; k < 4; k++) {
    if (green(k, UNIT_BUSH) >= 0) drawPlanetSprite(PLANET_BUSHES_AT + green(k, UNIT_BUSH) * 3 + k - 1, cx, cy);
  }
  // Finds stand at the very front
  static const int8_t spots[3] = {7, -12, 14};
  for (int k = 1; k < 4; k++) {
    for (int f = 0; at[k] && f < 3; f++) {
      if (at[k]->finds[f] == 0) continue;
      int x, y;
      planetPoint((k - 2) * PLANET_STEP + spots[f], 0, -4, cx, cy, x, y);
      drawPlanetSprite(PLANET_FINDS_AT + at[k]->finds[f] - 1, x, y);
    }
  }
  g_planetInk = 1;
}

// Text on the planet, shortened to fit.
static void drawPlanetText(const uint8_t* font, const String& textIn, int baseline, int maxW) {
  u8g2.setFont(font);
  String text = textIn;
  while (text.length() > 0 && u8g2.getUTF8Width(text.c_str()) > maxW) text.remove(text.length() - 1);
  text = text.substring(0, utf8CompletePrefixLen(text));
  int w = u8g2.getUTF8Width(text.c_str());
  gfx.fillRect((SCREEN_W - w) / 2 - 4, baseline - u8g2.getFontAscent() - 1, w + 8, u8g2.getFontAscent() + 3, 0);
  u8g2.setCursor((SCREEN_W - w) / 2, baseline);
  u8g2.print(text.c_str());
}

static int planetRepairPages(const PlanetSite& site) {
  return max(1, site.damage * PLANET_REPAIR_PAGES - site.repair);
}

static String planetSiteLabel(const PlanetSite& site) {
  if (site.building == PLANET_OPEN) return "Such dir aus, was hier entsteht!";
  String name = PLANET_BUILDING_NAMES[site.building];
  if (site.damage > 0 && site.plan) return "Baufällig! " + planOwedText(site);
  if (site.damage > 0) return "Baufällig! Lies noch " + String(planetRepairPages(site)) + " Seiten";
  if (site.permille >= 1000) return name + ", fertig gebaut";
  return name + ", " + String((int)site.permille / 10) + "% gelesen";
}

static void drawPlanetView(int center, const String& title, const String& line, const char* legend) {
  drawPlanetScene(center);
  drawPlanetText(u8g2_font_helvB08_te, title, 98, 190);
  drawPlanetText(u8g2_font_helvR08_te, line, 110, 220);
  drawCenteredLegend(legend, SCREEN_H - 2, true);
}

// The whole planet with all its buildings on the left, how things stand on the right
static void drawPlanetGlobe(int world, const String& news, const char* legend1, const char* legend2) {
  const int cx = 61, cy = 61;
  const uint8_t style = g_planet.extra.worlds[world];
  g_planetInk = style == WORLD_NIGHT ? 0 : 1;
  if (!g_planetInk) gfx.fillRect(0, 0, 123, SCREEN_H, 1);
  for (int i = 0; i < 14; i++) {
    uint32_t h = planetHash(world + 3, i);
    int x = 3 + h % 116, y = 3 + (h >> 10) % 116;
    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) < 58 * 58) continue;
    drawPlanetStar(x, y);
  }
  for (int pass = 0; pass < 2; pass++) {
    for (int k = 0; k < PLANET_WORLD_SITES; k++) {
      int i = world * PLANET_WORLD_SITES + k;
      if (i >= g_planet.head.count) continue;
      const PlanetSite& site = g_planet.sites[i];
      // Turned by 0, 30 or 60 degrees plus quarter turns
      if (pass == 0) {
        int angle = k * 60 + 30;
        uint8_t tree = site.green[UNIT_TREE_BETWEEN] != PLANET_OPEN ? site.green[UNIT_TREE_BETWEEN]
                     : site.green[UNIT_TREE_RIGHT] != PLANET_OPEN ? site.green[UNIT_TREE_RIGHT] : site.green[UNIT_TREE_LEFT];
        if (tree != PLANET_OPEN) drawPlanetSprite(PLANET_GLOBE_TREES_AT + tree * 3 + angle % 90 / 30, cx, cy, angle / 90);
      } else if (site.building != PLANET_OPEN) {
        int angle = k * 60;
        drawPlanetSprite(PLANET_GLOBE_AT + site.building * 15 + (planetStage(site) - 1) * 3 + angle % 90 / 30, cx, cy, angle / 90);
      }
    }
  }
  drawPlanetSprite(planetWorldDisc(style), cx, cy);
  g_planetInk = 1;

  int y = 14;
  auto row = [&](const uint8_t* font, const String& text, int step) {
    u8g2.setFont(font);
    u8g2.setCursor(129, y);
    u8g2.print(text.c_str());
    y += step;
  };
  int started, finished;
  planetWorldBooks(world, started, finished);
  row(u8g2_font_helvB12_te, planetWorldName(style), 14);
  row(u8g2_font_helvR08_te, "Welt " + String(world + 1) + ": " + String(finished) + " von " + String(PLANET_WORLD_SITES) + " fertig", 12);
  int left = (world + 1) * PLANET_WORLD_SITES - started;
  if (finished >= PLANET_WORLD_SITES) row(u8g2_font_helvB08_te, "Welt vollendet!", 17);
  else if (started >= PLANET_WORLD_SITES) row(u8g2_font_helvR08_te, "Alle Plätze belegt", 17);
  else row(u8g2_font_helvR08_te, String(left) + (left == 1 ? " Platz frei" : " Plätze frei"), 17);
  int todo = PLANET_DAY_PAGES - planetPagesToday();
  row(u8g2_font_helvB08_te, todo > 0 ? "Heute noch " + String(todo) + (todo == 1 ? " Seite" : " Seiten") : String("Heute geschafft!"), 12);
  int series = planetSeries();
  row(u8g2_font_helvR08_te, "Serie: " + String(series) + (series == 1 ? " Tag" : " Tage"), 12);
  row(u8g2_font_helvR08_te, "Fundstücke: " + String(planetFindsKnown()) + " von " + String(PLANET_FINDS), 13);
  if (news.length() > 0) row(u8g2_font_helvB08_te, news, 0);
  u8g2.setFont(u8g2_font_5x7_tf);
  drawLegend(legend1, 129, SCREEN_H - 11);
  drawLegend(legend2, 129, SCREEN_H - 2);
}

static void drawPlanetAlbum() {
  String title = "Fundstücke: " + String(planetFindsKnown()) + " von " + String(PLANET_FINDS);
  const int top = drawSectionHeader(title.c_str(), true) - UI_HEADER_GAP - 9;
  const int cols = 8, cellW = SCREEN_W / cols;
  const int cellH = (SCREEN_H - 10 - top) / 3;
  for (int i = 0; i < PLANET_FINDS; i++) {
    const int x = (i % cols) * cellW + cellW / 2 + 1;
    const int base = top + (i / cols + 1) * cellH - 1;
    if (g_planet.extra.finds[i] > 0) {
      drawPlanetSprite(PLANET_FINDS_AT + PLANET_FINDS + i, x, base);
    } else {
      gfx.drawRoundRect(x - 10, base - 20, 20, 20, 4, 1);
      u8g2.setFont(u8g2_font_helvR08_te);
      u8g2.setCursor(x - 3, base - 6);
      u8g2.print("?");
    }
  }
  drawCenteredLegend("1x: weiter   3x: Apps", SCREEN_H - 1);
}

// The site of the last read book, with little more than its title.
static void drawPlanetLockScreen() {
  decayPlanet();
  updateBatteryCached(false);
  drawPlanetScene(g_planet.head.last);
  if (g_planet.head.count > 0) {
    const PlanetSite& site = g_planet.sites[g_planet.head.last];
    drawPlanetText(u8g2_font_helvB08_te, String(site.title), 100, 190);
    const int w = 60, x = (SCREEN_W - w) / 2, done = w * site.permille / 1000;
    if (site.permille < 1000) {
      gfx.fillRect(x - 4, 105, w + 8, 8, 0);
      gfx.drawFastHLine(x, 109, w, 1);
      gfx.fillRect(x, 108, done, 3, 1);
    }
  }
  if (g_battery.valid && g_battery.pctShown < 10) drawPlanetText(u8g2_font_helvR08_te, "Bitte laden", 121, 120);
}

static int planetShownWorld() {
  return (g_planet.head.last / PLANET_WORLD_SITES + g_planetPage) % planetWorldCount();
}

static int planetWorldChoice(int world) {
  for (int k = 0; k < PLANET_WORLD_SITES; k++) {
    if (planetOpenChoice(world * PLANET_WORLD_SITES + k, 0) >= 0) return world * PLANET_WORLD_SITES + k;
  }
  return -1;
}

static void drawPlanet() {
  prepareMenuFrame();
  if (g_planetZoom) {
    const int i = g_planetSite;
    // Seen here, so there's no need for a note in the book
    if (planetSiteNews(i) && planetOpenChoice(i, 0) < 0) {
      g_planet.sites[i].shown = planetUnits(g_planet.sites[i]);
      g_planet.sites[i].repaired = 0;
      savePlanet();
    }
    const bool vacant = i >= g_planet.head.count;
    String title = vacant ? String("Freier Bauplatz") : String(g_planet.sites[i].title);
    String line = !vacant ? planetSiteLabel(g_planet.sites[i])
                          : g_planet.head.count == 0 ? String("Lies ein Buch, dann wächst hier etwas.")
                                                     : String("Platz für dein nächstes Buch");
    if (g_planetNews.length() > 0) line = g_planetNews;
    drawPlanetView(i, title, line, planetOpenChoice(i, 0) >= 0 ? "1x: drehen   2x: aussuchen   halten: Lockscreen"
                                                               : "1x: drehen  2x: Planet  halten: Lockscreen");
  } else if (g_planetPage < planetWorldCount()) {
    const int world = planetShownWorld();
    String news = g_planetNews;
    if (news.length() == 0 && planetWorldChoice(world) >= 0) news = "Such dir etwas aus!";
    drawPlanetGlobe(world, news, "1x: weiter 2x: ansehen", "halten: Lockscreen");
  } else {
    clearPlanetFinds();
    drawPlanetAlbum();
  }
  u8g2.setFont(MAIN_FONT);
  display.update();
}

static void enterPlanet() {
  decayPlanet();
  mode = MODE_PLANET;
  g_planetPage = 0;
  g_planetZoom = false;
  g_planetNews = "";
  drawPlanet();
}

// Pages: globes of all worlds (the current one first), finds, statistics.
// A double click on a globe leads to its building sites and back.
static void handleModePlanet() {
  if (btns.shortClick) {
    g_planetNews = "";
    if (g_planetZoom) {
      const int first = g_planetSite / PLANET_WORLD_SITES * PLANET_WORLD_SITES;
      int next = g_planetSite + 1;
      if (next >= first + PLANET_WORLD_SITES || next > g_planet.head.count) next = first;
      g_planetSite = next;
    } else if (g_planetPage == planetWorldCount()) {
      mode = MODE_STATS;
      drawStats();
      return;
    } else {
      g_planetPage++;
    }
    drawPlanet();
  } else if (btns.doubleClick) {
    g_planetNews = "";
    if (g_planetZoom) {
      if (planetOpenChoice(g_planetSite, 0) >= 0) {
        g_build = BuildState();
        g_build.site = g_planetSite;
        mode = MODE_BUILD;
        buildNext();
        return;
      }
      g_planetZoom = false;
    } else if (g_planetPage < planetWorldCount()) {
      const int world = planetShownWorld();
      const int open = planetWorldChoice(world);
      g_planetSite = open >= 0 ? open
                   : g_planet.head.last / PLANET_WORLD_SITES == world ? g_planet.head.last : world * PLANET_WORLD_SITES;
      g_planetZoom = true;
    }
    drawPlanet();
  } else if (btns.longClick) {
    bool on = !planetLockScreenOn();
    prefs.putInt("cfg_planet", on ? 1 : 0);
    g_planetNews = on ? "Lockscreen: Planet" : "Lockscreen: Standard";
    if (!g_planetZoom && g_planetPage >= planetWorldCount()) g_planetPage = 0;
    drawPlanet();
  }
}

// ---- Building: choices and news --------------------------------------------

// The planet grows without any clicks, too: what was offered before the last
// step and never chosen gets the first proposal.
static void choosePlanetOpen(int i, int units) {
  const BuildState saved = g_build;
  PlanetSite& site = g_planet.sites[i];
  auto choose = [&](int slot) {
    g_build.site = i;
    g_build.slot = slot;
    makeBuildOffers();
    return g_build.offers[0];
  };
  uint8_t& world = g_planet.extra.worlds[i / PLANET_WORLD_SITES];
  if (world == PLANET_OPEN) world = choose(UNIT_WORLD);
  if (site.building == PLANET_OPEN) site.building = choose(UNIT_STAGE);
  for (int u = 0; u < units; u++) {
    const int type = planetUnitType(u);
    if (type != UNIT_STAGE && site.green[type] == PLANET_OPEN) site.green[type] = choose(type);
  }
  g_build = saved;
}

static bool planetSiteNews(int i) {
  if (i < 0 || i >= g_planet.head.count) return false;
  const PlanetSite& site = g_planet.sites[i];
  return site.shown < planetUnits(site) || site.repaired;
}

static int planetNewFinds() {
  int count = g_planet.extra.news != 0 ? 1 : 0;
  for (uint8_t find : g_planet.extra.queue) if (find != 0) count++;
  return count;
}

static void clearPlanetFinds() {
  if (g_planet.extra.news == 0) return;
  g_planet.extra.news = 0;
  memset(g_planet.extra.queue, 0, sizeof(g_planet.extra.queue));
  savePlanet();
}

// Something to look at for the open book?
static bool planetPending() {
  loadPlanet();
  if (!planetCounts(g_reader.currentBookKey, g_reader.file.size())) return false;
  return planetNewFinds() > 0 || planetSiteNews(findPlanetSite(g_reader.currentBookKey));
}

// After turning a page: a short line instead of the progress bar, only for this
// page and only once per event. Reading always goes on.
static void updatePlanetNote() {
  g_planetNote = "";
  loadPlanet();
  const int i = findPlanetSite(g_reader.currentBookKey);
  const bool counts = planetCounts(g_reader.currentBookKey, g_reader.file.size());
  uint32_t build = 0;
  if (counts && planetSiteNews(i)) {
    const PlanetSite& site = g_planet.sites[i];
    build = planetHash(site.book, planetUnits(site) * 16 + site.repaired * 8 + site.damage) | 1;
  }
  const uint32_t finds = counts ? planetNewFinds() : g_noteFinds;
  if (build != g_noteBuild) {
    g_noteBuild = build;
    if (build != 0) {
      const PlanetSite& site = g_planet.sites[i];
      const int slot = site.repaired ? -1 : planetOpenChoice(i, 0);
      g_planetNote = slot == UNIT_WORLD ? String("Eine neue Welt wartet")
                   : slot == UNIT_STAGE ? String("Neuer Bauplatz")
                   : slot >= 0 ? String("Neue Pflanze")
                   : site.repaired ? String("Renoviert")
                   : String(PLANET_BUILDING_NAMES[site.building]) + ": Stufe " + String(planetStage(site));
      return;   // a find has its turn on the next page
    }
  }
  if (finds > g_noteFinds) {
    uint8_t last = g_planet.extra.news;
    for (uint8_t find : g_planet.extra.queue) if (find != 0) last = find;
    g_planetNote = String("Fundstück: ") + PLANET_FIND_NAMES[last - 1];
  }
  g_noteFinds = finds;
}

// Next screen after a quadruple click or the last page: the building site, all
// new finds, for a finished book the whole planet, then back to the book.
static bool planetShowNext() {
  if (planetSiteNews(g_build.site)) {
    buildNext();
    return true;
  }
  if (g_planet.extra.news != 0) {
    g_build.choosing = false;
    g_build.find = true;
    drawBuild();
    return true;
  }
  if (g_build.atEnd && !g_build.globe && g_build.site < g_planet.head.count) {
    g_build.choosing = g_build.find = false;
    g_build.globe = true;
    drawBuild();
    return true;
  }
  return false;
}

// Quadruple click while reading, or the book is finished. Returns true if the
// planet took over the screen.
static bool planetInterrupt(bool atEnd) {
  if (!planetCounts(g_reader.currentBookKey, g_reader.file.size())) return false;
  const int i = findPlanetSite(g_reader.currentBookKey);
  const bool pending = planetPending();
  if (!pending && (atEnd || i < 0)) return false;
  g_build = BuildState();
  g_build.site = i >= 0 ? i : PLANET_MAX_SITES;
  g_build.inReader = true;
  g_build.atEnd = atEnd;
  mode = MODE_BUILD;
  if (pending) planetShowNext();
  else buildNext();   // nothing new: just have a look
  return true;
}

// Three proposals that stay the same until the choice is made. Buildings the
// planet doesn't have yet come first.
static void makeBuildOffers() {
  const PlanetSite& site = g_planet.sites[g_build.site];
  int count = g_build.slot == UNIT_WORLD ? (int)WORLD_STYLES : g_build.slot == UNIT_STAGE ? PLANET_BUILDINGS : g_build.slot == UNIT_BUSH ? PLANET_BUSHES : PLANET_TREES;
  uint8_t used[PLANET_BUILDINGS] = {0};
  if (g_build.slot == UNIT_STAGE) {
    for (int i = 0; i < g_planet.head.count; i++) {
      uint8_t b = g_planet.sites[i].building;
      if (b != PLANET_OPEN && used[b] < 200) used[b]++;
    }
  }
  if (g_build.slot == UNIT_WORLD) {
    for (int w = 0; w < planetWorldCount(); w++) {
      if (g_planet.extra.worlds[w] < WORLD_STYLES) used[g_planet.extra.worlds[w]]++;
    }
  }
  for (int k = 0; k < 3; k++) {
    int best = -1;
    uint32_t bestKey = 0;
    for (int i = 0; i < count; i++) {
      if ((k > 0 && g_build.offers[0] == i) || (k > 1 && g_build.offers[1] == i)) continue;
      uint32_t key = ((uint32_t)used[i] << 24) | (planetHash(site.book, g_build.slot * 50 + i) >> 8);
      if (best < 0 || key < bestKey) { best = i; bestKey = key; }
    }
    // The first proposal for a Bible reading plan
    for (int i = 0; k == 0 && site.plan && g_build.slot == UNIT_STAGE && i < count; i++) {
      if (strcmp(PLANET_BUILDING_NAMES[i], "Kapelle") == 0) best = i;
    }
    g_build.offers[k] = best;
  }
}

static void drawBuildChoice() {
  const bool world = g_build.slot == UNIT_WORLD;
  const bool house = g_build.slot == UNIT_STAGE || world;
  const int cardW = 82;
  const int base = house ? 94 : 84;
  prepareMenuFrame();
  int top = drawSectionHeader(world ? "Eine neue Welt! Welche?" : house ? "Neuer Bauplatz!"
                              : g_build.slot == UNIT_BUSH ? "Was wächst am Boden?" : "Welcher Baum?", true) - UI_HEADER_GAP - 8;
  if (!house) top = max(top, base - 50);
  const int cy = base + PLANET_RADIUS;
  for (int k = 0; k < 3; k++) {
    int cx = 2 + k * cardW + cardW / 2;
    int option = g_build.offers[k];
    if (world) drawPlanetSprite(planetWorldDisc(option), cx, base - 33);
    else if (house) drawPlanetSprite(option * 15 + 4 * 3 + 1, cx, cy);
    else if (g_build.slot == UNIT_BUSH) drawPlanetSprite(PLANET_BUSHES_AT + option * 3 + 1, cx + PLANET_BUSH_SHIFT, cy);
    else drawPlanetTree(option, 0, cx, cy);
  }
  // Foundations reach into the planet: cut them off at the ground
  gfx.fillRect(0, base, SCREEN_W, SCREEN_H - base, 0);
  for (int k = 0; k < 3 && !world; k++) gfx.drawFastHLine(2 + k * cardW + 6, base, cardW - 12, 1);

  int x = 2 + g_build.option * cardW;
  gfx.drawRoundRect(x, top, cardW, base + 4 - top, 5, 1);
  gfx.drawRoundRect(x + 1, top + 1, cardW - 2, base + 2 - top, 4, 1);

  String name = planetOptionName(g_build.slot, g_build.offers[g_build.option]);
  u8g2.setFont(u8g2_font_helvB08_te);
  int w = u8g2.getUTF8Width(name.c_str());
  u8g2.setCursor(constrain(x + (cardW - w) / 2, 2, SCREEN_W - 2 - w), base + 15);
  u8g2.print(name.c_str());
  drawCenteredLegend(world ? "1x: weiter  2x: entdecken  3x: später"
                                   : house ? "1x: weiter  2x: bauen  halten: kein Bauplatz"
                                           : "1x: weiter  2x: pflanzen  3x: später", SCREEN_H - 2);
}

static String buildNews() {
  const PlanetSite& site = g_planet.sites[g_build.site];
  int units = planetUnits(site);
  String name = PLANET_BUILDING_NAMES[site.building];
  if (site.damage > 0) return String(site.repaired ? "Renoviert! Noch " : "Baufällig, noch ") + String(planetRepairPages(site)) + " Seiten";
  if (site.repaired) return name + ": wieder wie neu!";
  if (units >= PLANET_UNITS_PER_SITE) return "Geschafft! Fertig: " + name;
  if (units <= 1) return "Baubeginn: " + name;
  PlanetUnit type = planetUnitType(units - 1);
  if (type == UNIT_STAGE) return name + ": Stufe " + String(planetStage(site)) + " von 5";
  return "Neu: " + planetOptionName(type, site.green[type]) + ", " + String((int)site.permille / 10) + "% gelesen";
}

// Several finds that came together while reading
static void drawPlanetFinds(int count) {
  const int top = drawSectionHeader((String(count) + " neue Fundstücke").c_str(), true) - UI_HEADER_GAP - 9;
  const int cols = count <= 4 ? count : (count + 1) / 2;
  const int rows = count <= 4 ? 1 : 2;
  const int cellW = SCREEN_W / cols, cellH = (SCREEN_H - 10 - top) / rows;
  u8g2.setFont(u8g2_font_5x7_tf);
  for (int i = 0; i < count; i++) {
    const int find = (i == 0 ? g_planet.extra.news : g_planet.extra.queue[i - 1]) - 1;
    const int cx = (i % cols) * cellW + cellW / 2;
    const int base = rows == 1 ? top + cellH / 2 + 14 : top + (i / cols + 1) * cellH - 12;
    drawPlanetSprite(PLANET_FINDS_AT + PLANET_FINDS + find, cx, base);
    // Long names would run into each other
    String name = PLANET_FIND_NAMES[find];
    while (u8g2.getUTF8Width(name.c_str()) > cellW - 2) name.remove(name.length() - 1);
    name = name.substring(0, utf8CompletePrefixLen(name));
    u8g2.setCursor(cx - u8g2.getUTF8Width(name.c_str()) / 2, base + 9);
    u8g2.print(name.c_str());
  }
  drawCenteredLegend("1x: weiterlesen", SCREEN_H - 1);
}

static void drawPlanetFind() {
  if (planetNewFinds() > 1) {
    drawPlanetFinds(planetNewFinds());
    return;
  }
  const PlanetExtra& x = g_planet.extra;
  const int find = x.news - 1;
  drawSectionHeader(find >= PLANET_FIND_LEGENDARY ? "Ein ganz seltener Fund!"
                    : find >= PLANET_FIND_RARE ? "Ein seltenes Fundstück!" : "Fundstück!", true);
  const int base = 98;
  drawPlanetSprite(PLANET_FINDS_AT + 2 * PLANET_FINDS + find, 58, base);
  gfx.fillRect(18, base, 80, 2, 1);

  int y = 50;
  auto row = [&](const uint8_t* font, const String& text, int step) {
    u8g2.setFont(font);
    u8g2.setCursor(116, y);
    u8g2.print(text.c_str());
    y += step;
  };
  row(u8g2_font_helvB12_te, PLANET_FIND_NAMES[find], 15);
  row(u8g2_font_helvR08_te, x.finds[find] <= 1 ? String("Neu in deiner Sammlung") : "Schon " + String(x.finds[find]) + " mal gefunden", 12);
  row(u8g2_font_helvR08_te, String(planetFindsKnown()) + " von " + String(PLANET_FINDS) + " entdeckt", 17);
  if (x.newsDaily) row(u8g2_font_helvB08_te, "Für deine Serie!", 0);
  drawCenteredLegend("1x: weiterlesen", SCREEN_H - 2);
}

static void drawBuild() {
  if (g_build.choosing) {
    drawBuildChoice();
  } else {
    prepareMenuFrame();
    if (g_build.find) {
      drawPlanetFind();
    } else if (g_build.globe) {
      drawPlanetGlobe(g_build.site / PLANET_WORLD_SITES, "Buch geschafft!", "1x: weiter", "");
    } else if (g_build.plan) {
      drawPlanSite();
    } else {
      const PlanetSite& site = g_planet.sites[g_build.site];
      String next = planetNextStep(site);
      drawPlanetView(g_build.site, buildNews(), next.length() > 0 && site.damage == 0 ? next : String(site.title),
                     planetCanExclude() ? "1x: weiterlesen  halten: kein Bauplatz" : "1x: weiterlesen");
    }
  }
  u8g2.setFont(MAIN_FONT);
  display.update();
}

static void leaveBuild() {
  if (!g_build.inReader) {
    mode = MODE_PLANET;
    drawPlanet();
    return;
  }
  if (g_build.find) {
    clearPlanetFinds();
    g_build.find = false;
  } else if (!g_build.globe && g_build.site < g_planet.head.count) {
    PlanetSite& site = g_planet.sites[g_build.site];
    // New units since the renovation get their own screen
    if (site.repaired) site.repaired = 0;
    else site.shown = planetUnits(site);
    savePlanet();
  }
  g_build.skipped = 0;
  if (planetShowNext()) return;
  g_noteBuild = 0;
  g_noteFinds = 0;
  if (g_build.toPlan) {
    planShowList(PLAN_DUE);
    return;
  }
  mode = MODE_READER;
  if (g_build.atEnd) {
    finishBookDialog();
  } else {
    g_reader.pageTurnsSinceFull = FULL_REFRESH_EVERY_N_PAGES;
    renderCurrentPage();
  }
}

// Next open choice; after that the planet with the news (only while reading).
static void buildNext() {
  const PlanetSite& site = g_planet.sites[g_build.site];
  int slot = g_build.inReader && site.repaired ? -1 : planetOpenChoice(g_build.site, g_build.skipped);
  g_build.choosing = slot >= 0;
  if (g_build.choosing) {
    g_build.slot = slot;
    g_build.option = 0;
    makeBuildOffers();
  } else if (!g_build.inReader || g_build.skipped != 0) {
    leaveBuild();
    return;
  }
  drawBuild();
}

// Triple click: decide later. The choice comes back with the next progress and
// is always available in the app.
static void buildLater() {
  if (!g_build.choosing) {
    leaveBuild();
    return;
  }
  g_build.skipped |= 1 << g_build.slot;
  buildNext();
}

static void removePlanetSite(int i) {
  for (int k = i; k + 1 < g_planet.head.count; k++) g_planet.sites[k] = g_planet.sites[k + 1];
  g_planet.head.count--;
  for (int w = 1; w < PLANET_MAX_WORLDS; w++) {
    if (w * PLANET_WORLD_SITES >= g_planet.head.count) g_planet.extra.worlds[w] = PLANET_OPEN;
  }
  if (g_planet.head.last >= i && g_planet.head.last > 0) g_planet.head.last--;
  if (g_planetSite >= i && g_planetSite > 0) g_planetSite--;
  g_planetPage = min(g_planetPage, planetWorldCount());
  savePlanet();
}

static bool planetUnfinished(const String& bookKey) {
  const int i = findPlanetSite(bookKey);
  return i >= 0 && g_planet.sites[i].permille < 1000;
}

// Finished buildings stay forever. Without its book, an unfinished one could
// only fall into ruin and would block its place: it goes, the finds stay.
static void planetBookDeleted(const String& bookKey) {
  if (!planetUnfinished(bookKey)) return;
  removePlanetSite(findPlanetSite(bookKey));
  // Deleted over USB while its building site was on the screen
  if (mode == MODE_BUILD) enterLibraryRoot(true);
}

// Reading plans and the like can be taken off the planet as long as they aren't finished.
static bool planetCanExclude() {
  if (g_build.choosing) return g_build.slot == UNIT_STAGE;
  return g_build.inReader && !g_build.plan && !g_build.find && !g_build.globe && g_build.site < g_planet.head.count &&
         g_planet.sites[g_build.site].permille < 1000;
}

static void handleModeBuild() {
  const bool exclude = btns.longClick && planetCanExclude();
  if (!g_build.choosing && !exclude) {
    if (btns.shortClick || btns.doubleClick || btns.longClick) leaveBuild();
    return;
  }
  if (btns.shortClick) {
    g_build.option = (g_build.option + 1) % 3;
    drawBuild();
  } else if (btns.doubleClick) {
    PlanetSite& site = g_planet.sites[g_build.site];
    uint8_t choice = g_build.offers[g_build.option];
    if (g_build.slot == UNIT_WORLD) g_planet.extra.worlds[g_build.site / PLANET_WORLD_SITES] = choice;
    else if (g_build.slot == UNIT_STAGE) site.building = choice;
    else site.green[g_build.slot] = choice;
    savePlanet();
    buildNext();
  } else if (exclude) {
    // For reading plans and the like
    if (runChoiceDialog("Kein Bauplatz?", g_planet.sites[g_build.site].title, "Dieser Text z\xC3\xA4hlt dann nicht mit.",
                        "Kein Bauplatz", "Zur\xC3\xBC" "ck")) {
      char key[16];
      snprintf(key, sizeof(key), "b_%08lx_n", (unsigned long)g_planet.sites[g_build.site].book);
      prefs.putInt(key, 1);
      removePlanetSite(g_build.site);
      g_build.site = PLANET_MAX_SITES;   // gone
      leaveBuild();
    } else {
      drawBuild();
    }
  }
}

// ============================================================================
//  Reading plan: "Bibelleseplan <year>.txt"
//  One file with all days, each below a heading like "Donnerstag, 14. Januar",
//  followed by the passage and its text. It is read like a book, but a day at a
//  time: pages are counted from the start of the day, and every day gets ticked
//  off. The building site of the plan grows with the ticks instead of the pages.
//  The date comes from the computer with every sync (PALA:DATE).
// ============================================================================
static const char* const PLAN_MONTH_NAMES[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli",
                                            "August", "September", "Oktober", "November", "Dezember"};
static const char* const PLAN_WEEKDAY_NAMES[7] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};

// Days since 1970
static uint32_t planDate(int year, int month, int day) {
  if (month <= 2) { year--; month += 12; }
  return 365UL * year + year / 4 - year / 100 + year / 400 + (153 * (month - 3) + 2) / 5 + day - 1 - 719468UL;
}

// 0 = not known since the battery was empty or the firmware was flashed
static uint32_t planToday() {
  return g_clockOffset == 0 ? 0 : (uint32_t)(((int64_t)time(nullptr) + g_clockOffset) / 86400);
}

static void setPlanClock(int64_t localSeconds) {
  g_clockOffset = localSeconds - (int64_t)time(nullptr);
}

// The year of a reading plan, 0 for every other book
static int planYear(const String& path) {
  const String leaf = lastPathComponent(path);
  String name;
  for (size_t i = 0; i < leaf.length(); i++) {
    const char c = (char)asciiLower((uint8_t)leaf[i]);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) name += c;
  }
  const int at = name.indexOf("bibelleseplan");
  if (at < 0) return 0;
  const int year = name.substring(at + 13, at + 17).toInt();
  return year >= 2000 && year < 2100 ? year : 0;
}

static String planFilePath(const String& bookKey) {
  return "/pl_" + bookKey + ".bin";
}

static bool planBit(const uint8_t* bits, int day) {
  return day >= 0 && day < PLAN_DAYS && (bits[day / 8] & (1 << (day % 8)));
}

static void setPlanBit(uint8_t* bits, int day) {
  bits[day / 8] |= 1 << (day % 8);
}

static bool loadPlanFile(const String& bookKey, PlanFile& plan) {
  const String path = planFilePath(bookKey);
  if (!FS.exists(path)) return false;
  File f = FS.open(path, "r");
  if (!f) return false;
  PlanFile found;
  const bool ok = f.read((uint8_t*)&found, sizeof(found)) == (int)sizeof(found) && found.magic == PlanFile().magic;
  f.close();
  if (ok) plan = found;
  return ok;
}

static bool savePlanFile(const String& bookKey, const PlanFile& plan) {
  File f = FS.open("/plan.tmp", "w");
  if (!f) return false;
  const bool ok = f.write((const uint8_t*)&plan, sizeof(plan)) == sizeof(plan);
  f.close();
  if (ok) return FS.rename("/plan.tmp", planFilePath(bookKey));
  FS.remove("/plan.tmp");
  return false;
}

static int planTicks(const PlanFile& plan) {
  int count = 0;
  for (int d = 0; d < PLAN_DAYS; d++) if (planBit(plan.done, d)) count++;
  return count;
}

// Days from before the start only count once they are read.
static int planPermille(const PlanFile& plan) {
  int ticks = 0, total = 0;
  for (int d = 0; d < PLAN_DAYS; d++) {
    const bool done = planBit(plan.done, d);
    if (done) ticks++;
    if (done || (planBit(plan.have, d) && plan.firstDay + d >= plan.start)) total++;
  }
  return total == 0 ? 0 : ticks * 1000 / total;
}

static int planDamage(int owed) {
  return owed >= 7 ? 3 : owed >= 3 ? 2 : owed >= 1 ? 1 : 0;
}

// Counts the days that went by without a tick. Nothing happens without a date,
// before the first opening, or when the clock was set back.
static bool planAdvance(PlanFile& plan) {
  const uint32_t today = planToday();
  if (today == 0 || plan.seen == today) return false;
  if (plan.start == 0) plan.start = plan.seen = today;
  for (uint32_t d = plan.seen; d < today; d++) {
    const int day = (int)d - (int)plan.firstDay;
    if (planBit(plan.have, day) && !planBit(plan.done, day) && plan.owed < PLAN_MAX_OWED) plan.owed++;
  }
  plan.seen = today;
  return true;
}

// Takes progress and damage over to the building site.
static bool updatePlanSite(int i, const PlanFile& plan) {
  PlanetSite& site = g_planet.sites[i];
  const PlanetSite before = site;
  site.plan = 1;
  site.permille = max((int)site.permille, planPermille(plan));
  site.repair = plan.owed;
  site.damage = site.permille >= 1000 ? 0 : planDamage(plan.owed);
  site.repaired = 0;
  if (site.damage == 0 && site.built != planetUnits(site)) {
    const int units = site.built;
    site.built = planetUnits(site);
    if (units > 0 && site.permille < 1000) choosePlanetOpen(i, units);
  }
  return memcmp(&before, &site, sizeof(site)) != 0;
}

static String planSiteKey(const PlanetSite& site) {
  char key[16];
  snprintf(key, sizeof(key), "b_%08lx", (unsigned long)site.book);
  return String(key);
}

// For the planet and the lock screen, without opening the plan
static bool decayPlanSites() {
  bool changed = false;
  for (int i = 0; i < g_planet.head.count; i++) {
    PlanFile plan;
    if (!g_planet.sites[i].plan || !loadPlanFile(planSiteKey(g_planet.sites[i]), plan)) continue;
    if (planAdvance(plan)) savePlanFile(planSiteKey(g_planet.sites[i]), plan);
    if (updatePlanSite(i, plan)) changed = true;
  }
  return changed;
}

// When the building of a plan gets its next damage, always shortly after midnight; 0 = not soon.
static uint32_t planSecondsToDecay(const PlanetSite& site) {
  PlanFile plan;
  const uint32_t today = planToday();
  if (today == 0 || !loadPlanFile(planSiteKey(site), plan)) return 0;
  const uint32_t left = 86400 - (uint32_t)(((int64_t)time(nullptr) + g_clockOffset) % 86400);
  int owed = plan.owed;
  for (int n = 0; n < PLAN_MAX_OWED; n++) {
    const int day = (int)today + n - (int)plan.firstDay;
    if (planBit(plan.have, day) && !planBit(plan.done, day)) owed++;
    if (planDamage(owed) > planDamage(plan.owed)) return left + n * 86400UL + 60;
  }
  return 0;
}

static int planPermilleForBook(const String& path) {
  PlanFile plan;
  return loadPlanFile(prefKeyForBook(path), plan) ? planPermille(plan) : 0;
}

// For the word "offen" in the list of books
static bool planOpenToday(const String& path) {
  PlanFile plan;
  const uint32_t today = planToday();
  if (today == 0 || !loadPlanFile(prefKeyForBook(path), plan)) return false;
  const int day = (int)today - (int)plan.firstDay;
  return planBit(plan.have, day) && !planBit(plan.done, day);
}

// ---- Days of the open plan ---------------------------------------------------
static bool planActive() {
  return g_plan.count > 0 && g_reader.currentBookKey.length() > 0 && g_plan.bookKey == g_reader.currentBookKey;
}

// "Donnerstag, 14. Januar" -> day of the year, -1 for any other line
static int planHeadingDay(const String& line, int year) {
  int at = -1;
  for (const char* weekday : PLAN_WEEKDAY_NAMES) {
    if (line.startsWith(String(weekday) + ",")) at = strlen(weekday) + 1;
  }
  if (at < 0) return -1;
  while (at < (int)line.length() && line[at] == ' ') at++;
  int day = 0;
  while (at < (int)line.length() && line[at] >= '0' && line[at] <= '9' && day < 100) day = day * 10 + line[at++] - '0';
  if (at >= (int)line.length() || line[at] != '.') return -1;
  String month = line.substring(at + 1);
  month.trim();
  for (int m = 0; m < 12; m++) {
    if (month != PLAN_MONTH_NAMES[m]) continue;
    const uint32_t first = planDate(year, m + 1, 1);
    const uint32_t next = m == 11 ? planDate(year + 1, 1, 1) : planDate(year, m + 2, 1);
    return day >= 1 && day <= (int)(next - first) ? (int)(first - planDate(year, 1, 1)) + day - 1 : -1;
  }
  return -1;
}

// Finds the headings once and remembers them in the file that other books use for
// their chapters, so that it goes away together with an old text.
static void findPlanDays(int year) {
  const String cachePath = chapterCachePathForBook(g_reader.currentBookPath);
  const uint32_t size = g_reader.file.size();
  const uint32_t wanted[2] = {PLAN_INDEX_MAGIC, size};
  uint32_t head[2] = {0, 0};
  uint16_t count = 0;
  g_plan.count = 0;
  if (FS.exists(cachePath)) {
    File f = FS.open(cachePath, "r");
    if (f && f.read((uint8_t*)head, sizeof(head)) == (int)sizeof(head) && memcmp(head, wanted, sizeof(head)) == 0 &&
        f.read((uint8_t*)&count, sizeof(count)) == (int)sizeof(count) && count <= PLAN_DAYS &&
        f.read((uint8_t*)g_plan.days, sizeof(g_plan.days)) == (int)sizeof(g_plan.days) &&
        f.read((uint8_t*)g_plan.offsets, sizeof(g_plan.offsets)) == (int)sizeof(g_plan.offsets)) {
      g_plan.count = count;
    }
    if (f) f.close();
    if (g_plan.count > 0) return;
  }

  drawCenter("Bibelleseplan", "Einen Moment ...");
  String line;
  uint32_t pos = 0, lineStart = 0;
  uint8_t buf[512];
  auto endLine = [&]() {
    if (line.startsWith("\xEF\xBB\xBF")) line.remove(0, 3);
    line.trim();
    const int day = planHeadingDay(line, year);
    if (day >= 0 && g_plan.count < PLAN_DAYS && (g_plan.count == 0 || day > g_plan.days[g_plan.count - 1])) {
      g_plan.days[g_plan.count] = day;
      g_plan.offsets[g_plan.count++] = lineStart;
    }
    line = "";
  };
  g_reader.file.seek(0);
  while (pos < size) {
    const int got = g_reader.file.read(buf, sizeof(buf));
    if (got <= 0) break;
    for (int i = 0; i < got; i++, pos++) {
      if (buf[i] == '\n') {
        endLine();
        lineStart = pos + 1;
      } else if (line.length() < 48) {
        line += (char)buf[i];
      }
    }
  }
  endLine();
  if (g_plan.count == 0) return;

  File f = FS.open(cachePath, "w");
  if (!f) return;
  count = g_plan.count;
  f.write((const uint8_t*)wanted, sizeof(wanted));
  f.write((const uint8_t*)&count, sizeof(count));
  f.write((const uint8_t*)g_plan.days, sizeof(g_plan.days));
  f.write((const uint8_t*)g_plan.offsets, sizeof(g_plan.offsets));
  f.close();
}

static uint32_t planDayEnd(int i) {
  return i + 1 < g_plan.count ? g_plan.offsets[i + 1] : (uint32_t)g_reader.file.size();
}

// The line below the heading: "Psalm 23". Returns where the text begins.
static uint32_t planPassage(int i, String& passage) {
  uint32_t pos = g_plan.offsets[i];
  const uint32_t end = planDayEnd(i);
  passage = "";
  uint8_t buf[200];
  g_reader.file.seek(pos);
  const int got = g_reader.file.read(buf, min((uint32_t)sizeof(buf), end - pos));
  int at = 0;
  while (at < got && buf[at] != '\n') at++;
  while (at < got && (buf[at] == '\n' || buf[at] == '\r' || buf[at] == ' ')) at++;
  const uint32_t heading = pos + at;
  while (at < got && buf[at] != '\n') passage += (char)buf[at++];
  passage.trim();
  if (passage.length() <= 60) return pos + at;
  passage = "";   // the text follows without naming the passage
  return heading;
}

static uint32_t planDateOf(int i) {
  return g_plan.file.firstDay + g_plan.days[i];
}

static bool planDone(int i) {
  return planBit(g_plan.file.done, g_plan.days[i]);
}

static int planMonthOf(int i) {
  int month = 0;
  while (month < 11 && planDateOf(i) >= planDate(g_plan.year, month + 2, 1)) month++;
  return month;
}

static int planMonthDay(int i) {
  return planDateOf(i) - planDate(g_plan.year, planMonthOf(i) + 1, 1) + 1;
}

static const char* planWeekday(int i) {
  return PLAN_WEEKDAY_NAMES[(planDateOf(i) + 4) % 7];
}

static String planShortDate(int i) {
  return String(planMonthDay(i)) + "." + String(planMonthOf(i) + 1) + ".";
}

// Where today is in the plan, -1 = not in it or not known
static int planTodayIndex() {
  const uint32_t today = planToday();
  for (int i = 0; today != 0 && i < g_plan.count; i++) if (planDateOf(i) == today) return i;
  return -1;
}

// Without a date or outside the plan: the day after the last one that was ticked off
static int planNextIndex() {
  int next = 0;
  for (int i = 0; i < g_plan.count; i++) if (planDone(i)) next = i + 1;
  for (; next == 0 && next + 1 < g_plan.count && planDateOf(next) < g_plan.file.start; ) next++;
  return min(next, g_plan.count - 1);
}

static void planShowDayText(int i, int page) {
  String passage;
  g_plan.day = i;
  g_reader.endOffset = planDayEnd(i);
  g_reader.boldUntil = planPassage(i, passage);
  g_reader.pageOffsets[0] = g_plan.offsets[i];
  g_reader.knownPages = 1;
  g_reader.eofReached = false;
  g_reader.pageIndex = max(0, page);
  resetSaveThrottle();
  ensureOffsetsUpTo(g_reader.pageIndex + PREFETCH_AHEAD_PAGES);
}

// Called by openBookByIndex(). False: no days found, then it's a book like any other.
static bool openPlan() {
  const int year = planYear(g_reader.currentBookPath);
  g_plan.count = 0;
  if (year == 0) return false;
  findPlanDays(year);
  if (g_plan.count == 0) return false;
  clearChapters();
  g_plan.bookKey = g_reader.currentBookKey;
  g_plan.year = year;
  g_plan.file = PlanFile();
  loadPlanFile(g_plan.bookKey, g_plan.file);
  const PlanFile before = g_plan.file;
  g_plan.file.firstDay = planDate(year, 1, 1);
  memset(g_plan.file.have, 0, sizeof(g_plan.file.have));
  for (int i = 0; i < g_plan.count; i++) setPlanBit(g_plan.file.have, g_plan.days[i]);
  planAdvance(g_plan.file);
  if (memcmp(&before, &g_plan.file, sizeof(before)) != 0) savePlanFile(g_plan.bookKey, g_plan.file);

  // "_d": the day that was opened last, + 1; negative = it was left for the list
  const int saved = prefs.getInt((g_plan.bookKey + "_d").c_str(), 0);
  g_plan.reading = false;
  int open = -1;
  for (int i = 0; i < g_plan.count; i++) if (g_plan.days[i] + 1 == abs(saved)) open = i;
  if (open >= 0) {
    g_plan.reading = saved > 0;
    planShowDayText(open, prefs.getInt((g_plan.bookKey + "_p").c_str(), 0));
  } else {
    planShowDayText(planNextIndex(), 0);
  }
  return true;
}

static void savePlanPlace(bool reading) {
  g_plan.reading = reading;
  const int day = g_plan.days[g_plan.day] + 1;
  prefs.putInt((g_plan.bookKey + "_d").c_str(), reading ? day : -day);
}

static void openPlanDay(int i) {
  const bool resume = i == g_plan.day && !planDone(i);
  planShowDayText(i, resume ? prefs.getInt((g_plan.bookKey + "_p").c_str(), 0) : 0);
  savePlanPlace(true);
  saveProgressThrottled(true);
  mode = MODE_READER;
  g_planetNote = "";
  g_reader.pageTurnsSinceFull++;
  renderCurrentPage();
}

// ---- Lists and the end of a day ----------------------------------------------
static void drawPlanBox(int x, int y, int size, bool done) {
  const int line = size > 20 ? 2 : 1;
  for (int k = 0; k < line; k++) gfx.drawRect(x + k, y + k, size - 2 * k, size - 2 * k, 1);
  if (!done) return;
  for (int k = 0; k < (size > 20 ? 4 : size > 8 ? 2 : 1); k++) {
    gfx.drawLine(x + size / 4, y + size / 2 + k, x + size * 2 / 5, y + size * 2 / 3 + k, 1);
    gfx.drawLine(x + size * 2 / 5, y + size * 2 / 3 + k, x + size * 3 / 4, y + size / 4 + k, 1);
  }
}

static void fillPlanRows() {
  g_plan.rowCount = 0;
  g_plan.row = 0;
  auto add = [&](int value) {
    if (g_plan.rowCount < (int)(sizeof(g_plan.rows) / sizeof(g_plan.rows[0]))) g_plan.rows[g_plan.rowCount++] = value;
  };
  if (g_plan.view == PLAN_DUE) {
    const uint32_t today = planToday();
    const int todayAt = planTodayIndex();
    if (todayAt >= 0) add(todayAt);
    // Missed days stay here for a week, the oldest first
    for (int i = 0; today != 0 && i < g_plan.count; i++) {
      const uint32_t date = planDateOf(i);
      if (date >= today || date + 7 < today || date < g_plan.file.start || planDone(i)) continue;
      add(i);
    }
    if (g_plan.rowCount == 0) add(planNextIndex());
    add(-1);
    for (int r = g_plan.rowCount - 2; r >= 0; r--) if (!planDone(g_plan.rows[r])) g_plan.row = r;
  } else if (g_plan.view == PLAN_MONTHS) {
    for (int i = 0; i < g_plan.count; i++) {
      if (g_plan.rowCount == 0 || g_plan.rows[g_plan.rowCount - 1] != planMonthOf(i)) add(planMonthOf(i));
      if (planMonthOf(i) == g_plan.month) g_plan.row = g_plan.rowCount - 1;
    }
  } else {
    for (int i = 0; i < g_plan.count; i++) if (planMonthOf(i) == g_plan.month) add(i);
    for (int r = g_plan.rowCount - 1; r >= 0; r--) if (!planDone(g_plan.rows[r])) g_plan.row = r;
  }
}

static void drawPlanList() {
  prepareMenuFrame();
  const int ticks = planTicks(g_plan.file);
  const String title = g_plan.view == PLAN_DUE ? String("Bibelleseplan")
                     : g_plan.view == PLAN_MONTHS ? String("Alle Tage") : String(PLAN_MONTH_NAMES[g_plan.month]);
  const String count = String(ticks) + (ticks == 1 ? " Tag gelesen" : " Tage gelesen");
  u8g2.setFont(BOLD_FONT);
  const int titleY = u8g2.getFontAscent() + 3;
  u8g2.setCursor(MARGIN_X + 4, titleY);
  u8g2.print(title.c_str());
  u8g2.setFont(u8g2_font_helvR08_te);
  u8g2.setCursor(SCREEN_W - 4 - u8g2.getUTF8Width(count.c_str()), titleY);
  u8g2.print(count.c_str());
  gfx.drawFastHLine(0, titleY + 5, SCREEN_W, 1);

  u8g2.setFont(MAIN_FONT);
  const int ascent = u8g2.getFontAscent();
  const int top = titleY + 9, bottom = SCREEN_H - 11;
  int lineH = ascent - u8g2.getFontDescent() + 1;
  const int visible = min(g_plan.rowCount, max(1, (bottom - top) / lineH));
  lineH = min(lineH + 3, (bottom - top) / visible);
  const int first = constrain(g_plan.row - visible / 2, 0, g_plan.rowCount - visible);
  const int today = planTodayIndex();
  for (int r = first; r < first + visible; r++) {
    const int y = top + ascent + (r - first) * lineH;
    const int i = g_plan.rows[r];
    const bool selected = r == g_plan.row;
    String text, right;
    bool box = false, done = false;
    if (g_plan.view == PLAN_MONTHS) {
      int all = 0, read = 0;
      for (int k = 0; k < g_plan.count; k++) {
        if (planMonthOf(k) != i) continue;
        all++;
        if (planDone(k)) read++;
      }
      text = PLAN_MONTH_NAMES[i];
      right = String(read) + " von " + String(all);
    } else if (i < 0) {
      text = "Alle Tage";
    } else {
      String passage;
      planPassage(i, passage);
      box = true;
      done = planDone(i);
      const bool next = g_plan.view == PLAN_DUE && planToday() == 0;
      text = next ? String("Weiter mit") : i == today ? String("Heute") : String(planWeekday(i)).substring(0, 2) + " " + planShortDate(i);
      text += ": " + (passage.length() > 0 ? passage : planShortDate(i));
    }
    if (selected) gfx.fillTriangle(3, y - ascent / 2 - 4, 3, y - ascent / 2 + 4, 7, y - ascent / 2, 1);
    const int size = lineH < 13 ? 8 : 10;
    if (box) drawPlanBox(14, y - ascent / 2 - size / 2, size, done);
    u8g2.setFont(selected ? BOLD_FONT : MAIN_FONT);
    const int x = box ? 31 : 14;
    while (text.length() > 0 && u8g2.getUTF8Width(text.c_str()) > SCREEN_W - x - 2) {
      text.remove(text.length() - 1);
      text = text.substring(0, utf8CompletePrefixLen(text));
    }
    u8g2.setCursor(x, y);
    u8g2.print(text.c_str());
    if (right.length() > 0) {
      u8g2.setFont(u8g2_font_helvR08_te);
      u8g2.setCursor(SCREEN_W - 4 - u8g2.getUTF8Width(right.c_str()), y);
      u8g2.print(right.c_str());
    }
  }
  drawCenteredLegend(g_plan.view == PLAN_DUE ? "1x: weiter   2x: öffnen   3x: Bücher"
                     : g_plan.view == PLAN_MONTHS ? "1x: weiter   2x: öffnen   3x: zurück"
                                                  : "1x: weiter   2x: lesen   3x: zurück   halten: +7", SCREEN_H - 1);
  u8g2.setFont(MAIN_FONT);
  display.update();
}

// Takes the date over: for the list of the open plan and for its building site
static void updateOpenPlan() {
  if (planAdvance(g_plan.file)) savePlanFile(g_plan.bookKey, g_plan.file);
  const int i = findPlanetSite(g_plan.bookKey);
  if (i >= 0 && updatePlanSite(i, g_plan.file)) savePlanet();
}

static void planShowList(PlanView view) {
  if (!planActive() || (!g_reader.file && !reopenCurrentBookIfNeeded())) {
    enterLibraryRoot(true);
    return;
  }
  statsFlush();
  mode = MODE_PLAN;
  g_plan.view = view;
  if (view == PLAN_DUE) {
    savePlanPlace(false);
    updateOpenPlan();
    g_plan.month = planMonthOf(planTodayIndex() >= 0 ? planTodayIndex() : planNextIndex());
  }
  fillPlanRows();
  drawPlanList();
}

// After the last page of a day
static void planShowEnd() {
  saveProgressThrottled(true);
  statsFlush();
  mode = MODE_PLAN;
  g_plan.view = PLAN_END;
  const int i = g_plan.day;
  prepareMenuFrame();
  drawPlanBox(20, 37, 34, planDone(i));
  u8g2.setFont(u8g2_font_helvB10_te);
  u8g2.setCursor(70, 50);
  u8g2.print((String(planWeekday(i)) + ",").c_str());
  u8g2.setCursor(70, 67);
  u8g2.print((String(planMonthDay(i)) + ". " + PLAN_MONTH_NAMES[planMonthOf(i)]).c_str());
  u8g2.setFont(u8g2_font_helvR08_te);
  drawLegend(planDone(i) ? "1x: weiter" : "1x: abhaken", 70, 90);
  drawLegend("2x: zurück zum Text", 70, 103);
  u8g2.setFont(MAIN_FONT);
  display.update();
}

// ticked = day of the year + 1 that was just ticked off
static void planShowSite(bool fromReader, int ticked, bool healed, bool grown) {
  const int i = findPlanetSite(g_plan.bookKey);
  if (i < 0) return;
  updateOpenPlan();
  g_build = BuildState();
  g_build.site = i;
  g_build.inReader = true;
  g_build.plan = true;
  g_build.toPlan = !fromReader;
  g_build.ticked = ticked;
  g_build.healed = healed;
  g_build.grown = grown;
  mode = MODE_BUILD;
  buildNext();
}

static void tickPlanDay() {
  PlanFile& plan = g_plan.file;
  planAdvance(plan);
  const int day = g_plan.days[g_plan.day];
  const int damage = planDamage(plan.owed);
  setPlanBit(plan.done, day);
  if (plan.owed > 0) plan.owed--;
  if (!savePlanFile(g_plan.bookKey, plan)) {
    plan.done[day / 8] &= ~(1 << (day % 8));
    drawCenter("Speicher voll", "Nicht abgehakt");
    delay(1500);
    planShowEnd();
    return;
  }
  savePlanPlace(false);

  int i = findPlanetSite(g_plan.bookKey);
  if (i < 0 && g_planet.head.count < PLANET_MAX_SITES && prefs.getInt((g_plan.bookKey + "_n").c_str(), 0) != 1) {
    i = g_planet.head.count++;
    g_planet.sites[i] = PlanetSite();
    g_planet.sites[i].book = planetBookHash(g_plan.bookKey);
    g_planet.sites[i].plan = 1;
    setPlanetTitle(g_planet.sites[i], bookDisplayName(g_reader.currentBookPath));
  }
  if (i < 0) {
    planShowList(PLAN_DUE);
    return;
  }
  const int units = g_planet.sites[i].built;
  updatePlanSite(i, plan);
  if (planTicks(plan) % PLAN_FIND_EVERY == 0) addPlanetFind(i, false);
  g_planet.head.last = i;
  savePlanet();
  planShowSite(false, day + 1, damage > 0 && planDamage(plan.owed) == 0,
               g_planet.sites[i].damage == 0 && units != g_planet.sites[i].built);
}

static String planOwedText(const PlanetSite& site) {
  return "Noch " + String((int)site.repair) + (site.repair == 1 ? " Tag" : " Tage") + ", dann ist alles heil";
}

// The building site after a tick or four clicks
static void drawPlanSite() {
  const PlanetSite& site = g_planet.sites[g_build.site];
  if (g_build.ticked == 0) {
    drawPlanetView(g_build.site, String(site.title), planetSiteLabel(site), "1x: weiter");
    return;
  }
  String line;
  const int left = PLAN_FIND_EVERY - planTicks(g_plan.file) % PLAN_FIND_EVERY;
  if (site.permille >= 1000) line = "Geschafft! Der ganze Plan ist gelesen";
  else if (site.damage > 0) line = "Repariert! " + planOwedText(site);
  else if (g_build.healed) line = "Alles wieder heil!";
  else if (g_build.grown && site.building != PLANET_OPEN) line = buildNews();
  else if (left == PLAN_FIND_EVERY) line = "Du hast etwas gefunden!";
  else line = "Noch " + String(left) + (left == 1 ? " Tag" : " Tage") + " bis zum nächsten Fundstück";

  int at = 0;
  while (at + 1 < g_plan.count && g_plan.days[at] + 1 != g_build.ticked) at++;
  const String text = "Abgehakt: " + String(planMonthDay(at)) + ". " + PLAN_MONTH_NAMES[planMonthOf(at)];
  drawPlanetView(g_build.site, "    " + text, line, "1x: weiter");
  u8g2.setFont(u8g2_font_helvB08_te);
  drawPlanBox((SCREEN_W - u8g2.getUTF8Width(("    " + text).c_str())) / 2 - 1, 90, 9, true);
}

// Three clicks: one level up
static void planBack() {
  if (g_plan.view == PLAN_DUE) enterBooksList(g_reader.currentBookPath);
  else planShowList(g_plan.view == PLAN_MONTH ? PLAN_MONTHS : PLAN_DUE);
}

static void handleModePlan() {
  if (!planActive()) {
    enterLibraryRoot(true);
    return;
  }
  if (g_plan.view == PLAN_END) {
    if (btns.shortClick) {
      if (planDone(g_plan.day)) planShowList(PLAN_DUE);
      else tickPlanDay();
    } else if (btns.doubleClick) {
      mode = MODE_READER;
      renderCurrentPage();
    }
    return;
  }
  if (btns.quadClick) {
    planShowSite(false);
  } else if (btns.shortClick) {
    g_plan.row = (g_plan.row + 1) % g_plan.rowCount;
    drawPlanList();
  } else if (btns.longClick && g_plan.view == PLAN_MONTH) {
    g_plan.row = g_plan.row + 7 < g_plan.rowCount ? g_plan.row + 7 : 0;
    drawPlanList();
  } else if (btns.doubleClick) {
    const int i = g_plan.rows[g_plan.row];
    if (g_plan.view == PLAN_MONTHS) {
      g_plan.month = i;
      planShowList(PLAN_MONTH);
    } else if (i < 0) {
      planShowList(PLAN_MONTHS);
    } else {
      openPlanDay(i);
    }
  }
}

static void handleModeList() {
  if (!listHasVisibleItems()) {
    mode = MODE_LIBRARY;
    drawLibrary();
    return;
  }

  if (btns.shortClick) {
    g_list.selectedIndex++;
    if (g_list.selectedIndex >= g_list.count) g_list.selectedIndex = 0;
    drawListScreen();
    return;
  }

  if (btns.longClick) {
    if (g_list.selectedIndex >= 0 && g_list.selectedIndex < g_list.count) {
      g_list.items[g_list.selectedIndex].done = g_list.items[g_list.selectedIndex].done ? 0 : 1;
      saveListItems();
      drawListScreen();
    }
    return;
  }

  if (btns.doubleClick || btns.tripleClick) {
    mode = MODE_LIBRARY;
    drawLibrary();
    return;
  }
}

static void finishBookDialog() {
  String finishedPath = g_reader.currentBookPath;
  bool del = runChoiceDialog("Buch zu Ende gelesen", bookDisplayName(finishedPath),
                             "Vom Pala l\xC3\xB6schen?", "L\xC3\xB6schen", "Behalten");
  if (del) {
    safeCloseCurrentBook();
    deleteBookFile(finishedPath);
    enterBooksList("");
  } else {
    // Back to the last page with a clean full refresh.
    g_reader.pageTurnsSinceFull = FULL_REFRESH_EVERY_N_PAGES;
    renderCurrentPage();
  }
}

static void handleModeReader() {
  if (btns.quadClick) {
    g_planetNote = "";
    if (planActive()) planShowSite(true);
    else planetInterrupt(false);
    return;
  }

  if (btns.longClick) {
    // Anstatt der NVS-Bookmarks schreiben wir direkt in die zitate_log.txt:
    appendPageToQuotesLog();
    g_planetNote = "";   // makes room for the sign; the house stays

    g_reader.pageTurnsSinceFull++;
    renderCurrentPage();
    return;
  }

  if (btns.doubleClick) {
    if (g_reader.pageIndex > 0) {
      g_planetNote = "";
      g_reader.pageIndex--;
      saveProgressThrottled(false);
      g_reader.pageTurnsSinceFull++;
      renderCurrentPage();
    }
    return;
  }

  if (btns.shortClick) {
    int oldPage = g_reader.pageIndex;

    // 1. Prüfen, ob die nächste Seite erreichbar ist
    ensureOffsetsUpTo(g_reader.pageIndex + 1);

    // 2. Sind wir auf der letzten Seite angekommen UND drücken erneut weiter?
    bool isAtEnd = g_reader.eofReached && (g_reader.pageIndex >= g_reader.knownPages - 1);

    // Only forward page turns count as reading.
    statsPageRead(isAtEnd ? (planActive() ? g_reader.endOffset : (uint32_t)g_reader.file.size())
                          : g_reader.pageOffsets[min(g_reader.pageIndex + 1, g_reader.knownPages - 1)]);

    if (isAtEnd && planActive()) {
      planShowEnd();
      return;
    }
    if (isAtEnd) {
      g_planetNote = "";
      g_stats.finished = true;
      statsFlush();
      if (!planetInterrupt(true)) finishBookDialog();
      return;
    }

    // 3. Normales Weiterblättern
    g_reader.pageIndex++;

    if (g_reader.pageIndex >= g_reader.knownPages) {
      g_reader.pageIndex = max(0, g_reader.knownPages - 1);
    }

    if (g_reader.pageIndex != oldPage) {
      saveProgressThrottled(false);
      g_reader.pageTurnsSinceFull++;
      updatePlanetNote();
      renderCurrentPage();
    }
    return;
  }

  idlePrefetchReader();
}

static inline bool serialUploadActive() {
  return g_serUp.phase != SERUP_IDLE;
}

// ============================================================================
//  Main loop
// ============================================================================
static void idlePrefetchReader() {
  static uint32_t lastIdlePrefetchMs = 0;
  if (mode != MODE_READER) return;
  if (g_bookmarkUi.previewActive) return;
  if (!g_reader.file) return;
  if (g_reader.eofReached) return;
  uint32_t now = millis();
  if ((uint32_t)(now - lastIdlePrefetchMs) < 60) return;
  lastIdlePrefetchMs = now;
  ensureOffsetsUpTo(g_reader.pageIndex + READER_IDLE_PREFETCH_PAGES);
}

void loop() {
  cpuThrottle();

  if (g_serUp.phase == SERUP_DATA) {
    pollSerialUpload();
    return;
  }

  btns.poll();

  pollSerialUpload();

  if (g_serUp.phase != SERUP_IDLE) {
    return;
  }

  if (g_serUp.uploadDoneMs != 0 &&
      (uint32_t)(millis() - g_serUp.uploadDoneMs) >= 1500UL) {
    g_serUp.uploadDoneMs = 0;
    drawLibrary();
  }

  if (g_isrDropCount > BTN_QUEUE_RECOVER_THRESHOLD) {
    noInterrupts();
    g_isrDropCount = 0;
    interrupts();
    clearButtonQueue();
    btns.resetState();
  }

  if (btns.anyClick()) markUserActivity();

  if (ENABLE_DEEP_SLEEP && mode != MODE_UPLOAD && !serialUploadActive()) {
    if ((uint32_t)(millis() - lastUserActionMs) > sleepAfterMs()) {
      goToSleep();
      return;
    }
  }

  if (btns.tripleClick && mode == MODE_UPLOAD) {
    stopUploadModeToLibrary();
    return;
  }

  if (btns.tripleClick && mode != MODE_UPLOAD && mode != MODE_BM_PREVIEW) {
    // Reader -> Books list (current book preselected) -> Home
    // App -> Apps list (current app preselected) -> Home
    if (mode == MODE_PLAN) {
      planBack();
    } else if (mode == MODE_READER && planActive()) {
      saveProgressThrottled(true);
      planShowList(PLAN_DUE);
    } else if (mode == MODE_READER || mode == MODE_CHAPTERS) {
      enterBooksList(g_reader.currentBookPath);
    } else if (mode == MODE_BUILD) {
      buildLater();
    } else if (mode == MODE_PLANET || mode == MODE_STATS) {
      enterAppsList(LIB_ENTRY_PLANET);
    } else if (mode == MODE_PIG) {
      savePig();
      enterAppsList(LIB_ENTRY_PIG);
    } else {
      enterLibraryRoot(true);
    }
    resetInputFrontend();
    return;
  }

  switch (mode) {
    case MODE_UPLOAD:         handleModeUpload(); break;
    case MODE_ABOUT:          handleModeAbout(); break;
    case MODE_SETTINGS:       handleModeSettings(); break;
    case MODE_LIST:           handleModeList(); break;
    case MODE_BM_BOOK_SELECT: handleModeBookmarkBookSelect(); break;
    case MODE_BM_LIST:        handleModeBookmarkList(); break;
    case MODE_BM_PREVIEW:     handleModeBookmarkPreview(); break;
    case MODE_LIBRARY:        handleModeLibrary(); break;
    case MODE_READER:         handleModeReader(); break;
    case MODE_CHAPTERS:       handleModeChapters(); break;
    case MODE_STATS:          handleModeStats(); break;
    case MODE_PIG:            handleModePig(); break;
    case MODE_PLANET:         handleModePlanet(); break;
    case MODE_BUILD:          handleModeBuild(); break;
    case MODE_PLAN:           handleModePlan(); break;
  }

  // Animate a too-long selected library title as a scrolling marquee.
  // if (mode == MODE_LIBRARY && g_library.marqueeActive) {
  //   uint32_t now = millis();
  //   if ((uint32_t)(now - g_library.marqueeLastMs) < LIBRARY_MARQUEE_START_DELAY_MS) {
  //     // hold a moment before the title starts scrolling
  //   } else if ((uint32_t)(now - g_library.marqueeLastMs) >= LIBRARY_MARQUEE_STEP_MS) {
  //     g_library.marqueeLastMs = now;
  //     int idx = g_library.selectedItem;
  //     String label = libraryEntryLabel(idx);
  //     u8g2.setFont(BOLD_FONT);
  //     int textW = u8g2.getUTF8Width(label.c_str());
  //     int depth = (idx >= 0 && idx < g_library.entryCount) ? g_library.entryDepths[idx] : 0;
  //     int availW = (SCREEN_W - MARGIN_X) - (UI_LIST_LEFT + (depth * UI_DEPTH_INDENT) + libraryTextLeadIn(idx));
  //     int travel = textW - availW;
  //     if (travel < 0) travel = 0;
  //     if (g_library.marqueeOffset >= travel + LIBRARY_MARQUEE_HOLD_PX) {
  //       g_library.marqueeOffset = 0;
  //     } else {
  //       g_library.marqueeOffset += LIBRARY_MARQUEE_STEP_PX;
  //     }
  //     drawLibrary();
  //   }
  // }
}
