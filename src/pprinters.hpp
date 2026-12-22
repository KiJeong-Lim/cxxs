#ifndef PPRINTERS_HPP
#define PPRINTERS_HPP

// Pretty printers for character displays: an HD44780 LCD (16x2, 20x4, ...), or any
// display that shows a grid of characters. This is LcdPrinter from MeCapstone
// (github.com/KiJeong-Lim/MeCapstone), which laid a 16x2 I2C LCD out in sections of
// 8 characters, made to adapt to what it shows and where:
//   - The sections follow from the display: any width and height, and any number of
//     sections in a row (16 columns in 2 sections: 8 + 8; 20 in 3: 6 + 7 + 7).
//   - An item too long for its section takes the next sections of the row. One too
//     long for the row starts a row of its own and wraps at spaces.
//   - A number never loses digits to a section: it gives up decimals until it fits,
//     and if even that is not enough, it takes more sections like a long item.
//   - What does not fit on the screen comes in pages, each shown for a while in turn.
//   - Only the cells that change are sent to the display, and it is never cleared, so
//     nothing flickers and a slow I2C display gets as few bytes as possible.
//
// The display is a template argument. It can be any type with
//     static constexpr int COLUMNS, ROWS;                          // its size
//     void put(int row, int column, const char *text, int size); // shows text there
// so every buffer has the display's own size, fixed at compile time, and put() is an
// ordinary call that the compiler can inline. A template is made again for each display,
// so only what is small or depends on the display is in one: LcdScreen, which calls
// put(), and a thin LcdPrinter, which holds the buffers. The printing and the layout are
// in LcdPrinterBase, and the number formats in LcdFormat: one copy of them serves every
// display, and so can code that prints, as it can take an LcdPrinterBase &.
// No heap, no iostreams and only C headers (avr-gcc for an Arduino Uno has no C++
// library); the clock is os.millis() from cscratch.h.

#include <float.h>
#include <string.h>

#include "cscratch.h"

// Number formats, by integer arithmetic only, so a board needs no printf with floating
// point. Each returns the number of characters written to `out`.
class LcdFormat {
public:
    // n in base 2 to 16, with a '-' if `negative`; "?" for any other base.
    static int integer(char *out, bool negative, unsigned long long int magnitude, int base);
    // v rounded to `decimals` digits after the point (0 to 9). A '-' only if the
    // rounded value is not 0; past 19 digits, decimals are dropped, then "#".
    static int fixed(char *out, double v, int decimals);
};

// The first column of section k, when a row of `columns` is laid out in `sections`:
// the sections differ in width by one column at most.
inline int lcdSectionStart(const int k, const int columns, const int sections)
{
    return k * columns / sections;
}

// What a printer does whatever its display: it gathers the items and lays them out in a
// frame (see LcdPrinter). Code that prints can take an LcdPrinterBase &, and so serve
// every display with one copy.
class LcdPrinterBase {
public:
    LcdPrinterBase(const LcdPrinterBase &other) = delete;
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
protected:
    // frame: `lines` rows of `columns` characters, one after another; item: 4 * columns
    // characters, for an item of up to 2 * columns and the same item printed again.
    LcdPrinterBase(char *frame, int lines, int columns, int sections, char *item);
    ~LcdPrinterBase() = default;
    void finish(void);                // ends the last item, if one was begun
    int lineCount(void) const;        // lines in use
    bool changed;                     // since the frame was last shown
private:
    enum : int { MAX_NUMBERS = 4 };
    struct Number {                   // a double in `item`, to print again with fewer decimals
        double value;
        int decimals;
        int at;
        int size;
    };
    char *const frame;
    char *const item;
    const int max_lines;
    const int columns;
    const int section_count;
    int line_count;
    int slot;                         // where the next item starts: line * sections + section
    int item_size;
    Number numbers[MAX_NUMBERS];
    int number_count;
    void append(const char *text, int size);
    void printInteger(bool negative, unsigned long long int magnitude, int base);
    int render(int drop, char *out) const;
    int sectionStart(int k) const;    // as LcdScreen::sectionStart()
    void place(const char *text, int size);
    void fill(int line, int column, const char *text, int size, int end);
};

// LcdDisplayCheck<D>::OK: whether D has what a display needs, for a clear error
// message when it does not (concepts would say it better, but need C++20).
template <typename D>
class LcdDisplayCheck {
    template <typename T>
    static char (&probe(decltype(static_cast<T *>(nullptr)->put(0, 0, static_cast<const char *>(nullptr), 0)) *, decltype(T::COLUMNS + T::ROWS) *))[1];
    template <typename T>
    static char (&probe(...))[2];
public:
    static constexpr bool OK = sizeof(probe<D>(nullptr, nullptr)) == 1;
};

// The size of a display; 1 x 1 for a type that is not one, so that the static_assert in
// LcdScreen is all the compiler says about it.
template <typename D, bool = LcdDisplayCheck<D>::OK>
class LcdDisplaySize {
public:
    enum : int { COLUMNS = 1, ROWS = 1 };
};

template <typename D>
class LcdDisplaySize<D, true> {
public:
    enum : int { COLUMNS = D::COLUMNS, ROWS = D::ROWS };
};

// The buffer of an LcdPrinter, in a base class of its own so that it is there before
// LcdPrinterBase is given it.
template <int Size>
class LcdCells {
protected:
    char cells[Size > 0 ? Size : 1];
};

// A display and what it shows now. It lays the display out in sections, decides which
// page of a frame is due, and sends only the cells that differ from what is shown.
template <typename Display>
class LcdScreen {
    static_assert(LcdDisplayCheck<Display>::OK, "a display needs static COLUMNS and ROWS, and put(int row, int column, const char *text, int size)");
public:
    enum : int { COLUMNS = LcdDisplaySize<Display>::COLUMNS, ROWS = LcdDisplaySize<Display>::ROWS, MAX_SECTIONS = 8 };
    static_assert(COLUMNS > 0 && ROWS > 0, "a display has at least one column and one row");
    explicit LcdScreen(Display &display, int sections_per_row = 2, unsigned long int page_ms = 2000);
    LcdScreen(const LcdScreen &other) = delete;
    int sections(void) const;         // in a row, from 1 to the smaller of MAX_SECTIONS and COLUMNS
    int sectionStart(int k) const;    // the first column of section k; sectionStart(sections()) == COLUMNS
    int page(void) const;             // the page shown last, from 0
    int pages(void) const;            // in the frame shown last
    // Shows the page of a frame that is due; the frame is line_count rows of COLUMNS
    // characters, one after another.
    void present(const char *lines, int line_count);
    void redraw(void);                // forget what the display shows: the next present() sends every cell;
                                      // put() may call it, as when it had to start the display again
private:
    Display &display;
    int section_count;
    unsigned long int page_ms;
    int page_no;
    int page_count;
    unsigned long int page_since;
    bool fresh;                       // the display shows nothing known yet
    char shown[ROWS][COLUMNS];
};

// One screenful, as in MeCapstone: print() adds to the current item, println() and
// newline() end it, and the destructor shows the frame. Each item starts in the next
// section, so the screen reads like a table:
//     LcdPrinter<I2cLcd> lcd{ screen };
//     lcd.print("B1=");
//     lcd.println(3.8);     // "B1=3.80"
//     lcd.print(" ");
//     lcd.print(75.0);
//     lcd.println("%");     // " 75.00%", in the next section
// A '\n' in a text ends the item too. A frame holds LINES rows, two screenfuls unless
// said otherwise, and an item MAX_ITEM characters, two rows; what goes past them is
// dropped. The printing is in LcdPrinterBase.
// If the display's put() may throw, call show() yourself after the last item: it lets the
// exception out, and the next frame then sends every cell. A destructor cannot let one out.
template <typename Display, int LINES = 2 * LcdScreen<Display>::ROWS>
class LcdPrinter : private LcdCells<(LINES + 4) * LcdScreen<Display>::COLUMNS>, public LcdPrinterBase {
public:
    enum : int { COLUMNS = LcdScreen<Display>::COLUMNS, MAX_LINES = LINES, MAX_ITEM = 2 * COLUMNS };
    static_assert(LINES > 0, "a frame holds at least one row");
    explicit LcdPrinter(LcdScreen<Display> &screen);
    LcdPrinter(const LcdPrinter &other) = delete;
    ~LcdPrinter();
    void show(void);                  // presents the frame now (the destructor does it too)
private:
    LcdScreen<Display> &screen;
};

// A display on the console, inside a frame, to try the printer without an LCD: on the
// PC, or on a board's serial console next to its real display.
template <int Columns, int Rows>
class ConsoleLcd {
public:
    enum : int { COLUMNS = Columns, ROWS = Rows };
    static_assert(COLUMNS > 0 && ROWS > 0, "a display has at least one column and one row");
    ConsoleLcd(void);
    void put(int row, int column, const char *text, int size);
    void draw(void) const;            // writes the frame and the cells with os.write
    unsigned long int sent(void) const; // characters put() has been given, as an LCD would be
private:
    unsigned long int sent_count;
    char cells[ROWS][COLUMNS];
};

// ---- LcdFormat ----

inline int LcdFormat::integer(char *const out, const bool negative, unsigned long long int magnitude, const int base)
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

inline int LcdFormat::fixed(char *const out, const double v, int decimals)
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
    // Adding 0.5 rounds to the nearest whole number, except that the sum itself can be
    // rounded up: to 1 just below 0.5, and to the next number for the whole numbers from
    // 1 / DBL_EPSILON on, where a double has no fraction.
    const double product = magnitude * scale;
    const bool has_half = (product >= 0.5 && product < 1.0 / DBL_EPSILON);
    const unsigned long long int scaled = static_cast<unsigned long long int>(has_half ? product + 0.5 : product);
    size = integer(out, negative && scaled != 0, scaled / unit, 10);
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

// ---- LcdPrinterBase ----

inline LcdPrinterBase::LcdPrinterBase(char *const frame, const int lines, const int columns, const int sections, char *const item)
    : changed{ true }, frame{ frame }, item{ item }, max_lines{ lines }, columns{ columns }, section_count{ sections },
      line_count{ 0 }, slot{ 0 }, item_size{ 0 }, numbers{ }, number_count{ 0 }
{
    for (int i = 0; i < lines * columns; i++)
        frame[i] = ' ';
}

inline void LcdPrinterBase::finish()
{
    if (item_size > 0)
        newline();
}

inline int LcdPrinterBase::lineCount() const
{
    return line_count;
}

inline int LcdPrinterBase::sectionStart(const int k) const
{
    return lcdSectionStart(k, columns, section_count);
}

inline void LcdPrinterBase::append(const char *const text, const int size)
{
    for (int i = 0; i < size && item_size < 2 * columns; i++)
        item[item_size++] = text[i];
}

inline void LcdPrinterBase::print(const char *const text)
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

inline void LcdPrinterBase::print(const char c) // also the HD44780's own characters 0 to 7
{
    if (c == '\n')
        newline();
    else
        append(&c, 1);
}

inline void LcdPrinterBase::printInteger(const bool negative, const unsigned long long int magnitude, const int base)
{
    char text[72];

    append(text, LcdFormat::integer(text, negative, magnitude, base));
}

inline void LcdPrinterBase::print(const int n, const int base)
{
    print(static_cast<long long int>(n), base);
}

inline void LcdPrinterBase::print(const unsigned int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinterBase::print(const long int n, const int base)
{
    print(static_cast<long long int>(n), base);
}

inline void LcdPrinterBase::print(const unsigned long int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinterBase::print(const long long int n, const int base)
{
    // 0 - n as unsigned: also right for the most negative value
    printInteger(n < 0, n < 0 ? 0ULL - static_cast<unsigned long long int>(n) : static_cast<unsigned long long int>(n), base);
}

inline void LcdPrinterBase::print(const unsigned long long int n, const int base)
{
    printInteger(false, n, base);
}

inline void LcdPrinterBase::print(const double v, const int decimals)
{
    char text[40];
    const int size = LcdFormat::fixed(text, v, decimals);

    if (number_count < MAX_NUMBERS && item_size + size <= 2 * columns)
        numbers[number_count++] = Number{ v, decimals, item_size, size };
    append(text, size);
}

// The item, with each double printed with `drop` fewer decimals (at least 0). It is
// never longer than the item: fewer decimals take no more characters.
inline int LcdPrinterBase::render(const int drop, char *const out) const
{
    int size = 0, from = 0;

    for (int i = 0; i < number_count; i++) {
        const Number &number = numbers[i];
        while (from < number.at)
            out[size++] = item[from++];
        size += LcdFormat::fixed(out + size, number.value, number.decimals > drop ? number.decimals - drop : 0);
        from = number.at + number.size;
    }
    while (from < item_size)
        out[size++] = item[from++];
    return size;
}

// Ends the item and lays it out from `slot`. If it is too wide for its section and has
// doubles, it first tries them with fewer decimals; what still does not fit spreads out
// (place()) with every decimal it asked for.
inline void LcdPrinterBase::newline()
{
    const int k = slot % section_count;
    const int section_width = sectionStart(k + 1) - sectionStart(k);
    char *const text = item + 2 * columns; // the item printed again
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
inline void LcdPrinterBase::place(const char *const text, const int size)
{
    const int sections = section_count, width = columns; // copies: writes to the frame could change them, for all the compiler knows
    int line = slot / sections, k = slot % sections, from = 0;

    if (size > width - lcdSectionStart(k, width, sections) && k > 0) {
        line++;
        k = 0;
    }
    for (;;) {
        const int start = lcdSectionStart(k, width, sections);
        int take = size - from;
        if (take <= width - start) { // the rest fits in this row from section k
            int last = k;
            while (lcdSectionStart(last + 1, width, sections) - start < take)
                last++;
            fill(line, start, text + from, take, lcdSectionStart(last + 1, width, sections));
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
// the frame are dropped.
inline void LcdPrinterBase::fill(const int line, const int column, const char *const text, const int size, const int end)
{
    if (line >= max_lines)
        return;
    for (int c = column; c < end; c++)
        frame[line * columns + c] = (c - column < size ? text[c - column] : ' ');
    if (line + 1 > line_count)
        line_count = line + 1;
}

// ---- LcdScreen ----

template <typename Display>
LcdScreen<Display>::LcdScreen(Display &display, const int sections_per_row, const unsigned long int page_ms)
    : display(display), section_count{ 1 }, page_ms{ page_ms }, page_no{ 0 }, page_count{ 1 }, page_since{ 0 }, fresh{ true }, shown{ }
{
    section_count = sections_per_row < 1 ? 1 : sections_per_row > MAX_SECTIONS ? MAX_SECTIONS : sections_per_row;
    if (section_count > COLUMNS)
        section_count = COLUMNS;
}

template <typename Display>
int LcdScreen<Display>::sections() const
{
    return section_count;
}

template <typename Display>
int LcdScreen<Display>::sectionStart(const int k) const
{
    return lcdSectionStart(k, COLUMNS, section_count);
}

template <typename Display>
int LcdScreen<Display>::page() const
{
    return page_no;
}

template <typename Display>
int LcdScreen<Display>::pages() const
{
    return page_count;
}

template <typename Display>
void LcdScreen<Display>::redraw()
{
    fresh = true;
}

// A frame of up to ROWS lines is shown as it is. A longer one is shown a page of ROWS
// lines at a time: its first page at once, then each present() that comes page_ms or
// more after the page went up moves on to the next page, round and round.
template <typename Display>
void LcdScreen<Display>::present(const char *const lines, const int line_count)
{
    const int pages = line_count <= ROWS ? 1 : (line_count + ROWS - 1) / ROWS;
    const unsigned long int now = os.millis();
    const bool all = fresh; // send every cell
    struct Attempt {        // if put() throws, nobody knows what the display shows
        bool &fresh;
        bool failed;
        ~Attempt()
        {
            if (failed)
                fresh = true;
        }
    } attempt{ fresh, true };

    fresh = false; // now and not at the end, as put() may call redraw()
    if (pages != page_count) { // another layout: begin with its first page
        page_count = pages;
        page_no = 0;
        page_since = now;
    }
    else if (pages > 1 && now - page_since >= page_ms) {
        page_no = (page_no + 1) % pages;
        page_since = now;
    }
    for (int r = 0; r < ROWS; r++) {
        const int line = page_no * ROWS + r; // past the frame's lines, the row is blank
        int c = 0;

        while (c < COLUMNS) {
            int size = 0;
            while (c + size < COLUMNS) { // the cells from c on that change
                const char cell = (line < line_count ? lines[line * COLUMNS + c + size] : ' ');
                if (!all && shown[r][c + size] == cell)
                    break;
                shown[r][c + size] = cell;
                size++;
            }
            if (size > 0) { // they are in `shown` now
                display.put(r, c, &shown[r][c], size);
                c += size;
            }
            else
                c++;
        }
    }
    attempt.failed = false;
}

// ---- LcdPrinter ----

template <typename Display, int LINES>
LcdPrinter<Display, LINES>::LcdPrinter(LcdScreen<Display> &screen)
    : LcdPrinterBase(this->cells, LINES, COLUMNS, screen.sections(), this->cells + LINES * COLUMNS), screen(screen)
{
}

template <typename Display, int LINES>
LcdPrinter<Display, LINES>::~LcdPrinter()
{
    finish();
    if (changed)
        show();
}

template <typename Display, int LINES>
void LcdPrinter<Display, LINES>::show()
{
    changed = false; // even if put() throws: the destructor must not try again
    screen.present(this->cells, lineCount());
}

// ---- ConsoleLcd ----

template <int Columns, int Rows>
ConsoleLcd<Columns, Rows>::ConsoleLcd()
    : sent_count{ 0 }, cells{ }
{
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLUMNS; c++)
            cells[r][c] = ' ';
}

template <int Columns, int Rows>
void ConsoleLcd<Columns, Rows>::put(const int row, const int column, const char *const text, const int size)
{
    for (int i = 0; i < size; i++)
        if (row >= 0 && row < ROWS && column + i >= 0 && column + i < COLUMNS)
            cells[row][column + i] = text[i];
    sent_count += static_cast<unsigned long int>(size);
}

template <int Columns, int Rows>
void ConsoleLcd<Columns, Rows>::draw() const
{
    char line[COLUMNS + 2];
    const size_t newline_size = strlen(os.newline);

    line[0] = '+';
    for (int c = 0; c < COLUMNS; c++)
        line[c + 1] = '-';
    line[COLUMNS + 1] = '+';
    os.write(line, static_cast<size_t>(COLUMNS + 2));
    os.write(os.newline, newline_size);
    for (int r = 0; r < ROWS; r++) {
        line[0] = '|';
        for (int c = 0; c < COLUMNS; c++) // the HD44780's own characters 0 to 7 show as '*'
            line[c + 1] = (static_cast<unsigned char>(cells[r][c]) < 0x20 ? '*' : cells[r][c]);
        line[COLUMNS + 1] = '|';
        os.write(line, static_cast<size_t>(COLUMNS + 2));
        os.write(os.newline, newline_size);
    }
    line[0] = '+';
    for (int c = 0; c < COLUMNS; c++)
        line[c + 1] = '-';
    line[COLUMNS + 1] = '+';
    os.write(line, static_cast<size_t>(COLUMNS + 2));
    os.write(os.newline, newline_size);
}

template <int Columns, int Rows>
unsigned long int ConsoleLcd<Columns, Rows>::sent() const
{
    return sent_count;
}

#endif
