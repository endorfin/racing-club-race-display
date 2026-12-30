#include <SD.h>

#include "display.h"

#include <LovyanGFX.hpp>

#include "device.h"
#include "pictures.h"
#include "screens.h"

#define FADE_MS 300
#define NOTICE_MS 6000
// What LovyanGFX takes for a picture in one piece, and what has to be left for the radio.
#define PNG_BLOCK (46 * 1024)
#define JPEG_BLOCK (4 * 1024)
#define PICTURE_SPARE (12 * 1024)
#define BANDS (320 / BAND)

class Display : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 ili;
  lgfx::Panel_ST7789 st;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;

 public:
  void use(PanelChoice choice, bool inverted) {
    lgfx::Panel_LCD &panel = choice == PanelChoice::ILI9341 ? (lgfx::Panel_LCD &)ili : (lgfx::Panel_LCD &)st;
    auto wires = bus.config();
    wires.spi_host = HSPI_HOST;
    wires.spi_mode = 0;
    wires.spi_3wire = false;
    wires.freq_write = 40000000;
    wires.freq_read = 8000000;
    wires.dma_channel = SPI_DMA_CH_AUTO;
    wires.pin_sclk = 14;
    wires.pin_mosi = 13;
    wires.pin_miso = 12;
    wires.pin_dc = 2;
    bus.config(wires);
    panel.setBus(&bus);
    auto size = panel.config();
    size.pin_cs = 15;
    size.pin_rst = -1;
    size.panel_width = 240;
    size.panel_height = 320;
    size.invert = inverted;
    // The boards with an ILI9341 show everything turned by 180 degrees.
    size.offset_rotation = choice == PanelChoice::ILI9341 ? 2 : 0;
    size.bus_shared = false;
    panel.config(size);
    auto lamp = light.config();
    lamp.pin_bl = 21;
    lamp.freq = 12000;
    lamp.pwm_channel = 7;
    light.config(lamp);
    panel.setLight(&light);
    setPanel(&panel);
    init();
    // There is no reset line: clear what an earlier setup left in the controller.
    startWrite();
    writeCommand(0x01);
    endWrite();
    delay(150);
    init();
  }

  // An ILI9341 answers 0x04 with zeros, an ST7789 with 85 85 52 or 81 81 B3. The 9341 in 0xD3 does not come
  // over SPI: read in one go, that register is zero on both.
  bool isIli9341() {
    uint32_t id = panel()->readCommand(0x04, 0, 3), status = panel()->readCommand(0x09, 0, 3);
    ::printf("display: id %06x, status %06x\r\n", id, status);
    return (id & 0xFF) == 0 && status != 0;
  }
};

static Display lcd;
static lgfx::LGFX_Sprite band(&lcd);
static PanelChoice panel;
static uint32_t shown[BANDS];
static bool known[BANDS];

static struct {
  bool on;
  int index;
  int top;
  int height;
  int caption;
  bool notice;
  bool noticed;
  uint32_t since;
} picture = {false, -1};

static bool offers;
static bool idle;

static void forget() { memset(known, 0, sizeof known); }

enum class Fade { Off, Out, In };
static Fade fade;
static uint32_t fadeAt;
static int light;

void displayBrightness(const Settings &settings) {
  light = settings.brightness * 255 / 100;
  if (fade == Fade::Off) lcd.setBrightness(light);
}

static void startFade(Fade to) {
  fade = to;
  fadeAt = millis();
  if (fade == Fade::Off) lcd.setBrightness(light);
}

void displayFade() {
  if (fade == Fade::Off) return;
  uint32_t passed = millis() - fadeAt;
  if (fade == Fade::In && passed >= FADE_MS) return startFade(Fade::Off);
  float share = min(passed / (float)FADE_MS, 1.0f);
  if (fade == Fade::Out) share = 1 - share;
  lcd.setBrightness(light * share * share);
}

static void orient(const Settings &settings) {
  static const uint8_t straight[] = {3, 0, 1, 2}, mirrored[] = {5, 6, 7, 4};
  lcd.setRotation((settings.mirrored ? mirrored : straight)[settings.orientation]);
  fade = Fade::Off;
  displayBrightness(settings);
  if (band.width() != lcd.width() || !band.getBuffer()) {
    band.deleteSprite();
    band.setColorDepth(16);
    if (!band.createSprite(lcd.width(), BAND)) printf("display: no memory\r\n");
  }
  picture.on = false;
  forget();
}

static void drawLogo() {
  View view = {lcd.width(), lcd.height(), 0, false, false, 0, -1, false};
  for (int top = 0; top < lcd.height(); top += BAND) {
    band.fillScreen(0);
    screensLogo(band, top, view, 0, view.height);
    band.pushSprite(0, top);
  }
}

void displayBegin(const Settings &settings) {
  panel = settings.panel == PanelChoice::Detect ? PanelChoice::ST7789 : settings.panel;
  lcd.use(panel, settings.inverted);
  lcd.setBrightness(0);
  if (settings.panel == PanelChoice::Detect && lcd.isIli9341()) {
    panel = PanelChoice::ILI9341;
    lcd.use(panel, settings.inverted);
  }
  printf("display: %s\r\n", displayPanel());
  screensBegin();
  lcd.fillScreen(0);
  orient(settings);
  drawLogo();
}

void displayApply(const Settings &settings) {
  lcd.invertDisplay(settings.inverted);
  orient(settings);
  lcd.fillScreen(0);
}

bool displayOffers() { return offers; }
bool displayIdle() { return idle; }
bool displayPicture() { return idle && picture.on; }
int displayWidth() { return lcd.width(); }
int displayHeight() { return lcd.height(); }

const char *displayPanel() { return panel == PanelChoice::ILI9341 ? "ILI9341" : "ST7789"; }

static bool roomFor(int index) {
  uint32_t block = picturesPng(index) ? PNG_BLOCK : JPEG_BLOCK;
  return ESP.getMaxAllocHeap() >= block && ESP.getFreeHeap() >= block + PICTURE_SPARE;
}

// The next one there is room for, -1 if there is none.
static int pictureAfter(int index) {
  for (int step = 1; step <= picturesCount(); step++) {
    int next = (index + step) % picturesCount();
    if (roomFor(next)) return next;
  }
  return -1;
}

static bool drawPicture() {
  char path[64];
  Image image;
  if (!picturesPath(picture.index, path, sizeof path) || !pictureRead(path, image)) return false;
  float scale = min((float)lcd.width() / image.width, (float)lcd.height() / image.height);
  int w = lroundf(image.width * scale), h = lroundf(image.height * scale);
  // The best time covers the edge of a picture that fills the screen, but not more than a quarter of it.
  int room = lcd.height() - picture.caption, cut = 0;
  if (h > room && (h - room) * 4 <= h) {
    cut = (h - room) / 2;
    h = room;
  }
  bool below = picture.caption && lcd.height() - h >= picture.caption;
  int top = below ? 0 : (lcd.height() - h) / 2;
  if (!picture.on || top != picture.top || h != picture.height) {
    picture.top = top;
    picture.height = h;
    lcd.fillScreen(0);
    forget();
  }
  int left = (lcd.width() - w) / 2;
  if (image.jpeg) return lcd.drawJpgFile(SD, path, left, top, w, h, 0, cut, scale, scale);
  bool drawn = lcd.drawPngFile(SD, path, left, top, w, h, 0, cut, scale, scale);
  lcd.releasePngMemory();
  return drawn;
}

// With an update on offer, the logo takes a turn among the pictures, since it carries the notice.
static void followPictures(bool offered, uint32_t interval) {
  uint32_t now = millis();
  picturesLook(now);
  int next = pictureAfter(picture.index);
  if (next < 0) {
    if (picture.on) forget();
    picture.on = false;
    if (fade != Fade::Off) startFade(Fade::Off);
    return;
  }
  if ((picture.on || picture.notice) && now - picture.since < (picture.notice ? NOTICE_MS : interval)) return;
  if (picture.on && next == picture.index && !offered) return;
  if (picture.on || picture.notice) {
    if (fade != Fade::Out) startFade(Fade::Out);
    if (now - fadeAt < FADE_MS || fadeAt > now) return;
    startFade(Fade::In);
  }
  bool round = picture.on && next <= picture.index;
  if (offered && (round || !picture.noticed)) {
    picture.on = false;
    picture.notice = picture.noticed = true;
    picture.since = now;
    forget();
    return;
  }
  picture.noticed = offered;
  // Decoding and a secure connection do not fit into the memory at once.
  if (!memoryTake(0)) {
    picture.since = now;
    return;
  }
  picture.index = next;
  bool drawn = drawPicture();
  memoryGive();
  if (!drawn) {
    printf("display: picture %d not readable\r\n", picture.index);
    picturesDrop(picture.index);
    lcd.fillScreen(0);
    forget();
  }
  picture.on = drawn;
  picture.notice = false;
  picture.since = now;
  if (fade == Fade::In) startFade(Fade::In);
}

void displayRender(const Feed &feed, const Settings &settings, bool linked, int update, const char *offer, bool missed,
                   const Menu *menu, bool start) {
  uint32_t now = millis();
  View view = {lcd.width(), lcd.height(), now, linked, false, 0, update, settings.best, offer, missed, nullptr, start};
  idle = update < 0 && feedScreen(feed, now) == Screen::Idle;
  if (idle) view.menu = menu;
  if (idle && !menu && !start) {
    int caption = captionHeight(feed.live, view);
    if (caption != picture.caption) {
      picture.caption = caption;
      picture.on = false;
      forget();
    }
    followPictures(offer[0], settings.interval * 1000UL);
  } else {
    if (fade != Fade::Off) startFade(Fade::Off);
    if (picture.on) forget();
    picture.on = false;
  }
  view.picture = picture.on;
  offers = idle && !menu && !picture.on && offer[0];
  view.captionTop = picture.top + picture.height;
  for (int i = 0; i * BAND < lcd.height(); i++) {
    int top = i * BAND, from = top, height = BAND;
    if (picture.on) {
      int below = picture.top + picture.height;
      if (top + BAND <= below) continue;
      from = max(top, below);
      height = top + BAND - from;
    }
    screensDraw(band, top, feed, view);
    const uint32_t *pixels = (const uint32_t *)band.getBuffer();
    uint32_t hash = 2166136261u;
    for (int p = 0; p < lcd.width() * BAND / 2; p++) hash = (hash ^ pixels[p]) * 16777619u;
    if (known[i] && hash == shown[i]) continue;
    lcd.setClipRect(0, from, lcd.width(), height);
    band.pushSprite(0, top);
    lcd.clearClipRect();
    shown[i] = hash;
    known[i] = true;
  }
}
