#ifndef PPRINTERS_HPP
#define PPRINTERS_HPP

// Pretty printers for character displays: an HD44780 LCD (16x2, 20x4, ...), or any
// display that shows a grid of characters. This is LcdPrinter from MeCapstone
// (github.com/KiJeong-Lim/MeCapstone), which laid a 16x2 I2C LCD out in sections of
// 8 characters, made to adapt to what it shows and where:
//   - The sections follow from the display at run time: any width and height, and
//     any number of sections in a row (16 columns in 2 sections: 8 + 8; 20 in 3: 6 + 7 + 7).
//   - An item too long for its section takes the next sections of the row. One too
//     long for the row starts a row of its own and wraps at spaces.
//   - A number never loses digits to a section: it gives up decimals until it fits,
//     and if even that is not enough, it takes more sections like a long item.
//   - What does not fit on the screen comes in pages, each shown for a while in turn.
//   - Only the cells that change are sent to the display, and it is never cleared, so
//     nothing flickers and a slow I2C display gets as few bytes as possible.
// It is all in this header, with no heap and no iostreams; the clock is os.millis()
// from cscratch.h. On a board with little RAM, shrink the limits below (for a 16x2
// LCD: LCD_MAX_COLUMNS 16, LCD_MAX_ROWS 2, LCD_MAX_LINES 4), the same in every file.

#include <string.h> // C headers only, so that avr-gcc (an Arduino Uno) can build this too

#include "cscratch.h"

#ifndef LCD_MAX_COLUMNS
#define LCD_MAX_COLUMNS 40 // the widest display LcdScreen drives (an HD44780 has at most 40)
#endif
#ifndef LCD_MAX_ROWS
#define LCD_MAX_ROWS 4     // the tallest display
#endif
#ifndef LCD_MAX_LINES
#define LCD_MAX_LINES 8    // rows in one LcdPrinter: what does not fit on the display makes pages
#endif

// A display of rows() x columns() character cells. A board implements put() with its
// LCD driver, for example with LiquidCrystal_I2C: lcd.setCursor(column, row), then
// lcd.write() each character.
class CharDisplay {
public:
    virtual int columns(void) const = 0;
    virtual int rows(void) const = 0;
    // Shows `size` characters of `text` in `row`, from `column` on. They stay there
    // until something else is put over them.
    virtual void put(int row, int column, const char *text, int size) = 0;
protected:
    ~CharDisplay() = default;
};

// A display and what it shows now. It lays the display out in sections, decides which
// page of a frame is due, and sends only the cells that differ from what is shown.
class LcdScreen {
public:
    enum : int { MAX_COLUMNS = LCD_MAX_COLUMNS, MAX_ROWS = LCD_MAX_ROWS, MAX_SECTIONS = 8 };
    explicit LcdScreen(CharDisplay &display, int sections_per_row = 2, unsigned long int page_ms = 2000);
    LcdScreen(const LcdScreen &other) = delete;
    int columns(void) const;          // the display's, up to MAX_COLUMNS
    int rows(void) const;             // the display's, up to MAX_ROWS
    int sections(void) const;         // in a row
    int sectionStart(int k) const;    // the first column of section k; sectionStart(sections()) == columns()
    int page(void) const;             // the page shown last, from 0
    int pages(void) const;            // in the frame shown last
    void present(const char (*lines)[MAX_COLUMNS], int line_count); // shows the page that is due
    void redraw(void);                // forget what the display shows: the next present() sends every cell
private:
    CharDisplay &display;
    int width;
    int height;
    int section_count;
    unsigned long int page_ms;
    int page_no;
    int page_count;
    unsigned long int page_since;
    bool fresh;                       // the display shows nothing known yet
    char shown[MAX_ROWS][MAX_COLUMNS];
};

// One screenful, as in MeCapstone: print() adds to the current item, println() and
// newline() end it, and the destructor shows the frame. Each item starts in the next
// section, so the screen reads like a table:
//     LcdPrinter lcd{ screen };
//     lcd.print("B1=");
//     lcd.println(3.8);     // "B1=3.80"
//     lcd.print(" ");
//     lcd.print(75.0);
//     lcd.println("%");     // " 75.00%", in the next section
// A '\n' in a text ends the item too.
class LcdPrinter {
public:
    enum : int { MAX_LINES = LCD_MAX_LINES, MAX_ITEM = 2 * LcdScreen::MAX_COLUMNS, MAX_NUMBERS = 4 };
    explicit LcdPrinter(LcdScreen &screen);
    LcdPrinter(const LcdPrinter &other) = delete;
    ~LcdPrinter();
    void print(const char *text);
    void print(char c);
    void print(int n, int base = 10);
    void print(unsigned int n, int base = 10);
    void print(long int n, int base = 10);
    void print(unsigned long int n, int base = 10);
    void print(long long int n, int base = 10);
    void print(unsigned long long int n, int base = 10);
    void print(double v, int decimals = 2);
    template <typename T>
    void println(const T &x)
    {
        print(x);
        newline();
    }
    template <typename T>
    void println(const T &x, const int format) // base of an integer, decimals of a double
    {
        print(x, format);
        newline();
    }
    void newline(void);               // ends the item; an empty item leaves its section blank
    void show(void);                  // presents the frame now (the destructor does it too)
    // Text helpers, public for the tests. Each returns the number of characters written.
    static int formatInteger(char *out, bool negative, unsigned long long int magnitude, int base);
    static int formatFixed(char *out, double v, int decimals);
private:
    struct Number {                   // a double in `item`, to print again with fewer decimals
        double value;
        int decimals;
        int at;
        int size;
    };
    LcdScreen &screen;
    char lines[MAX_LINES][LcdScreen::MAX_COLUMNS];
    int line_count;                   // lines in use
    int slot;                         // where the next item starts: line * sections + section
    char item[MAX_ITEM];
    int item_size;
    Number numbers[MAX_NUMBERS];
    int number_count;
    bool changed;                     // since the last show()
    void append(const char *text, int size);
    void printInteger(bool negative, unsigned long long int magnitude, int base);
    int render(int drop, char *out) const;
    void place(const char *text, int size);
    void fill(int line, int column, const char *text, int size, int end);
};

// A CharDisplay on the console, inside a frame, to try LcdPrinter without an LCD: on
// the PC, or on a board's serial console next to its real display.
class ConsoleLcd : public CharDisplay {
public:
    ConsoleLcd(int columns, int rows);
    int columns(void) const override;
    int rows(void) const override;
    void put(int row, int column, const char *text, int size) override;
    void draw(void) const;            // writes the frame and the cells with os.write
    unsigned long int sent(void) const; // characters put() has been given, as an LCD would be
private:
    int width;
    int height;
    unsigned long int sent_count;
    char cells[LcdScreen::MAX_ROWS][LcdScreen::MAX_COLUMNS];
};

// ---- LcdScreen ----

inline LcdScreen::LcdScreen(CharDisplay &display, const int sections_per_row, const unsigned long int page_ms)
    : display(display), width{ 1 }, height{ 1 }, section_count{ 1 }, page_ms{ page_ms }, page_no{ 0 }, page_count{ 1 }, page_since{ 0 }, fresh{ true }, shown{ }
{
    const int w = display.columns(), h = display.rows();

    width = w < 1 ? 1 : w > MAX_COLUMNS ? MAX_COLUMNS : w;
    height = h < 1 ? 1 : h > MAX_ROWS ? MAX_ROWS : h;
    section_count = sections_per_row < 1 ? 1 : sections_per_row > MAX_SECTIONS ? MAX_SECTIONS : sections_per_row;
    if (section_count > width)
        section_count = width;
}

inline int LcdScreen::columns() const
{
    return width;
}

inline int LcdScreen::rows() const
{
    return height;
}

inline int LcdScreen::sections() const
{
    return section_count;
}

inline int LcdScreen::sectionStart(const int k) const
{
    return k * width / section_count;
}

inline int LcdScreen::page() const
{
    return page_no;
}

inline int LcdScreen::pages() const
{
    return page_count;
}

inline void LcdScreen::redraw()
{
    fresh = true;
}

// A frame of up to `height` lines is shown as it is. A longer one is shown a page of
// `height` lines at a time: its first page at once, then each present() that comes
// page_ms or more after the page went up moves on to the next page, round and round.
inline void LcdScreen::present(const char (*const lines)[MAX_COLUMNS], const int line_count)
{
    const int pages = line_count <= height ? 1 : (line_count + height - 1) / height;
    const unsigned long int now = os.millis();

    if (pages != page_count) { // another layout: begin with its first page
        page_count = pages;
        page_no = 0;
        page_since = now;
    }
    else if (pages > 1 && now - page_since >= page_ms) {
        page_no = (page_no + 1) % pages;
        page_since = now;
    }
    for (int r = 0; r < height; r++) {
        const int line = page_no * height + r; // past the frame's lines, the row is blank
        int c = 0;

        while (c < width) {
            char run[MAX_COLUMNS];
            int size = 0;
            while (c + size < width) { // the cells from c on that change
                const char cell = (line < line_count ? lines[line][c + size] : ' ');
                if (!fresh && shown[r][c + size] == cell)
                    break;
                run[size] = cell;
                shown[r][c + size] = cell;
                size++;
            }
            if (size > 0) {
                display.put(r, c, run, size);
                c += size;
            }
            else
                c++;
        }
    }
    fresh = false;
}

// ---- LcdPrinter ----

inline LcdPrinter::LcdPrinter(LcdScreen &screen)
    : screen(screen), lines{ }, line_count{ 0 }, slot{ 0 }, item{ }, item_size{ 0 }, numbers{ }, number_count{ 0 }, changed{ true }
{
    for (int l = 0; l < MAX_LINES; l++)
        for (int c = 0; c < LcdScreen::MAX_COLUMNS; c++)
            lines[l][c] = ' ';
}

inline LcdPrinter::~LcdPrinter()
{
    if (item_size > 0)
        newline();
    if (changed)
        show();
}

inline void LcdPrinter::show()
{
    screen.present(lines, line_count);
    changed = false;
}

inline void LcdPrinter::append(const char *const text, const int size)
{
    for (int i = 0; i < size && item_size < MAX_ITEM; i++)
        item[item_size++] = text[i];
}

inline void LcdPrinter::print(const char *const text)
{
    if (text == nullptr) {
        append("(null)", 6);
        return;
    }
    for (const char *p = text; *p != '\0'; p++) {
        if (*p == '\n')
            newline();
        else
            append(p, 1);
    }
}

inline void LcdPrinter::print(const char c) // also the HD44780's own characters 0 to 7
{
    if (c == '\n')
        newline();
    else
        append(&c, 1);
}

inline void LcdPrinter::printInteger(const bool negative, const unsigned long long int magnitude, const int base)
{
    char text[72];

    append(text, formatInteger(text, negative, magnitude, base));
}

inline void LcdPrinter::print(const int n, const int base)
{
    print(static_cast<long long int>(n), base);
}

inline void LcdPrinter::print(const unsigned int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinter::print(const long int n, const int base)
{
    print(static_cast<long long int>(n), base);
}

inline void LcdPrinter::print(const unsigned long int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinter::print(const long long int n, const int base)
{
    // 0 - n as unsigned: also right for the most negative value
    printInteger(n < 0, n < 0 ? 0ULL - static_cast<unsigned long long int>(n) : static_cast<unsigned long long int>(n), base);
}

inline void LcdPrinter::print(const unsigned long long int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinter::print(const double v, const int decimals)
{
    char text[40];
    const int size = formatFixed(text, v, decimals);

    if (number_count < MAX_NUMBERS && item_size + size <= MAX_ITEM)
        numbers[number_count++] = Number{ v, decimals, item_size, size };
    append(text, size);
}

// n in base 2 to 16, with a '-' if `negative`; "?" for any other base.
inline int LcdPrinter::formatInteger(char *const out, const bool negative, unsigned long long int magnitude, const int base)
{
    char digits[64];
    int count = 0, size = 0;

    if (base < 2 || base > 16) {
        out[0] = '?';
        return 1;
    }
    do {
        digits[count++] = "0123456789ABCDEF"[magnitude % static_cast<unsigned int>(base)];
        magnitude /= static_cast<unsigned int>(base);
    } while (magnitude > 0);
    if (negative)
        out[size++] = '-';
    while (count > 0)
        out[size++] = digits[--count];
    return size;
}

// v rounded to `decimals` digits after the point (0 to 9), by integer arithmetic, so a
// board needs no printf with floating point. A '-' only if the rounded value is not 0.
// Values too large for 19 digits give up decimals; past that they show as "#".
inline int LcdPrinter::formatFixed(char *const out, const double v, int decimals)
{
    const bool negative = v < 0.0;
    const double magnitude = negative ? -v : v;
    double scale = 1.0;
    unsigned long long int unit = 1;
    int size = 0;

    if (v != v) {
        out[0] = 'n', out[1] = 'a', out[2] = 'n';
        return 3;
    }
    if (magnitude - magnitude != 0.0) { // infinity (inf - inf is not a number)
        if (negative)
            out[size++] = '-';
        out[size++] = 'i', out[size++] = 'n', out[size++] = 'f';
        return size;
    }
    decimals = decimals < 0 ? 0 : decimals > 9 ? 9 : decimals;
    for (int i = 0; i < decimals; i++) {
        scale *= 10.0;
        unit *= 10;
    }
    while (decimals > 0 && magnitude * scale >= 9.0e18) {
        decimals--;
        scale /= 10.0;
        unit /= 10;
    }
    if (magnitude * scale >= 9.0e18) {
        out[0] = '#';
        return 1;
    }
    const unsigned long long int scaled = static_cast<unsigned long long int>(magnitude * scale + 0.5);
    size = formatInteger(out, negative && scaled != 0, scaled / unit, 10);
    if (decimals > 0) {
        unsigned long long int fraction = scaled % unit;
        out[size++] = '.';
        for (int i = decimals; i-- > 0; ) {
            out[size + i] = static_cast<char>('0' + fraction % 10);
            fraction /= 10;
        }
        size += decimals;
    }
    return size;
}

// The item, with each double printed with `drop` fewer decimals (at least 0).
inline int LcdPrinter::render(const int drop, char *const out) const
{
    int size = 0, from = 0;

    for (int i = 0; i < number_count; i++) {
        const Number &number = numbers[i];
        while (from < number.at)
            out[size++] = item[from++];
        size += formatFixed(out + size, number.value, number.decimals > drop ? number.decimals - drop : 0);
        from = number.at + number.size;
    }
    while (from < item_size)
        out[size++] = item[from++];
    return size;
}

// Ends the item and lays it out from `slot`. If it is too wide for its section and has
// doubles, it first tries them with fewer decimals; what still does not fit spreads out
// (place()) with every decimal it asked for.
inline void LcdPrinter::newline()
{
    const int k = slot % screen.sections();
    const int section_width = screen.sectionStart(k + 1) - screen.sectionStart(k);
    char text[MAX_ITEM];
    int size = render(0, text), most = 0;

    for (int i = 0; i < number_count; i++)
        most = numbers[i].decimals > most ? numbers[i].decimals : most;
    for (int drop = 1; size > section_width && drop <= most; drop++) {
        size = render(drop, text);
        if (size > section_width && drop == most)
            size = render(0, text);
    }
    place(text, size);
    item_size = 0;
    number_count = 0;
    changed = true;
}

// Puts a finished item at `slot`: in its section if it fits, else in as many sections
// of the row as it takes. One wider than the rest of the row goes to the start of the
// next row, and wraps at spaces (or, for a word wider than a row, anywhere) over as many
// rows as it takes. The next item starts in the section after the last one used.
inline void LcdPrinter::place(const char *const text, const int size)
{
    const int width = screen.columns(), sections = screen.sections();
    int line = slot / sections, k = slot % sections, from = 0;

    if (size > width - screen.sectionStart(k) && k > 0) {
        line++;
        k = 0;
    }
    for (;;) {
        int take = size - from;
        if (take <= width - screen.sectionStart(k)) { // the rest fits in this row from section k
            int last = k;
            while (screen.sectionStart(last + 1) - screen.sectionStart(k) < take)
                last++;
            fill(line, screen.sectionStart(k), text + from, take, screen.sectionStart(last + 1));
            slot = line * sections + last + 1;
            return;
        }
        take = width;
        for (int i = width; i > 0; i--) // end at the last space before the edge, if there is one
            if (text[from + i] == ' ') {
                take = i;
                break;
            }
        fill(line, 0, text + from, take, width);
        from += take;
        while (from < size && text[from] == ' ')
            from++;
        line++;
        k = 0;
        if (from == size) { // only spaces were left
            slot = line * sections;
            return;
        }
    }
}

// Writes `size` characters at (line, column) and blanks the rest up to `end`. Lines past
// MAX_LINES are dropped.
inline void LcdPrinter::fill(const int line, const int column, const char *const text, const int size, const int end)
{
    if (line >= MAX_LINES)
        return;
    for (int c = column; c < end; c++)
        lines[line][c] = (c - column < size ? text[c - column] : ' ');
    if (line + 1 > line_count)
        line_count = line + 1;
}

// ---- ConsoleLcd ----

inline ConsoleLcd::ConsoleLcd(const int columns, const int rows)
    : width{ columns < 1 ? 1 : columns > LcdScreen::MAX_COLUMNS ? LcdScreen::MAX_COLUMNS : columns },
      height{ rows < 1 ? 1 : rows > LcdScreen::MAX_ROWS ? LcdScreen::MAX_ROWS : rows }, sent_count{ 0 }, cells{ }
{
    for (int r = 0; r < LcdScreen::MAX_ROWS; r++)
        for (int c = 0; c < LcdScreen::MAX_COLUMNS; c++)
            cells[r][c] = ' ';
}

inline int ConsoleLcd::columns() const
{
    return width;
}

inline int ConsoleLcd::rows() const
{
    return height;
}

inline void ConsoleLcd::put(const int row, const int column, const char *const text, const int size)
{
    for (int i = 0; i < size; i++)
        if (row >= 0 && row < height && column + i >= 0 && column + i < width)
            cells[row][column + i] = text[i];
    sent_count += static_cast<unsigned long int>(size);
}

inline void ConsoleLcd::draw() const
{
    char line[LcdScreen::MAX_COLUMNS + 2];
    const size_t newline_size = strlen(os.newline);

    line[0] = '+';
    for (int c = 0; c < width; c++)
        line[c + 1] = '-';
    line[width + 1] = '+';
    os.write(line, static_cast<size_t>(width + 2));
    os.write(os.newline, newline_size);
    for (int r = 0; r < height; r++) {
        line[0] = '|';
        for (int c = 0; c < width; c++) // the HD44780's own characters 0 to 7 show as '*'
            line[c + 1] = (static_cast<unsigned char>(cells[r][c]) < 0x20 ? '*' : cells[r][c]);
        line[width + 1] = '|';
        os.write(line, static_cast<size_t>(width + 2));
        os.write(os.newline, newline_size);
    }
    line[0] = '+';
    for (int c = 0; c < width; c++)
        line[c + 1] = '-';
    line[width + 1] = '+';
    os.write(line, static_cast<size_t>(width + 2));
    os.write(os.newline, newline_size);
}

inline unsigned long int ConsoleLcd::sent() const
{
    return sent_count;
}

#endif
