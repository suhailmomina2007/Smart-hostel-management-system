// =====================================================================
//  SMART HOSTEL MANAGEMENT SYSTEM - GRAPHICAL GUI
//  Win32 + GDI only. Works in Dev-C++ 5.11 and Embarcadero Dev-C++ 6.3
//
//  LINKER SETTINGS
//    Project > Project Options > Parameters > Linker:
//        -lgdi32 -luser32 -lcomctl32 -mwindows
//    (single file, no project: Tools > Compiler Options > tick
//     "Add the following commands when calling the linker" and paste them)
//
//  Visual features: gradient header, hostel floor-plan map (rooms turn
//  green / amber / red by occupancy), animated corridor + road traffic,
//  availability traffic lights, coloured rounded buttons, live status cards.
// =====================================================================

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <cstdlib>
#include <cctype>

using namespace std;

#ifndef WM_MOUSELEAVE
#define WM_MOUSELEAVE 0x02A3
#endif
#ifndef IDC_HAND
#define IDC_HAND MAKEINTRESOURCE(32649)
#endif

#define HOSTEL_NAME "University Hostel"
#define MAX_STUDENTS 100
#define MAX_ROOMS 10
#define MAX_FEES 200

// ---------------------------------------------------------------------
// Colour palette
// ---------------------------------------------------------------------
#define C_PANEL   RGB(236,240,245)
#define C_NAVY    RGB(22,40,70)
#define C_BLUE    RGB(37,99,210)
#define C_TEAL    RGB(38,166,154)
#define C_SLATE   RGB(96,125,139)
#define C_RED     RGB(214,69,65)
#define C_PURPLE  RGB(126,87,194)
#define C_ORANGE  RGB(245,140,40)
#define C_GREY    RGB(108,117,130)
#define C_GREEN   RGB(46,160,100)
#define C_AMBER   RGB(240,172,35)
#define C_TEXT    RGB(30,41,59)
#define C_MUTED   RGB(100,110,125)
#define C_WHITE   RGB(255,255,255)

// ---------------------------------------------------------------------
// Layout (client area is WIN_W x WIN_H)
// ---------------------------------------------------------------------
const int WIN_W   = 1180;
const int WIN_H   = 680;
const int HEAD_H  = 60;
const int SCENE_W = 560;     // left: hostel map
const int PX      = 575;     // right panel content left
const int PW      = 590;     // right panel content width

// ---------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------
struct Student {
    int id, age, semester, roomNumber;
    char gender;
    string name, department, phone, address;
    bool active;
};

struct Room {
    int roomNumber, capacity, occupied;
    string type;
    double monthlyRent;
};

struct Fee {
    int studentId;
    double amountPaid;
    string date;
};

vector<Student> students;
vector<Room> rooms;
vector<Fee> fees;

int nextStudentId = 1001;

HWND hMain, hOutput;
HINSTANCE hInst;

HFONT hFont, fTitle, fSub, fB16, fB14, fB12, fN12, fRoom, fMono;
HDC memDC = NULL;
HBITMAP memBmp = NULL;

int tick = 0;                       // animation counter
int g_activeId = 0;                 // last clicked button
string g_lastAction = "None yet";

HWND hHover = NULL;
WNDPROC oldBtnProc = NULL;

enum {
    ID_ADD = 101, ID_VIEW, ID_SEARCH, ID_UPDATE, ID_DELETE,
    ID_ROOMS, ID_ASSIGN, ID_CHANGE, ID_PAYMENT, ID_FEE_REPORT,
    ID_REPORTS, ID_SAVE, ID_EXIT
};

string inputValue;
string g_prompt;
HWND hInputEdit = NULL;
HBRUSH hPanelBrush = NULL;

// ---------------------------------------------------------------------
// Conversion helpers (older Dev-C++ friendly)
// ---------------------------------------------------------------------
int toInt(const string& value) {
    char* end = NULL;
    long result = strtol(value.c_str(), &end, 10);

    if (end == value.c_str() || *end != '\0')
        throw 1;

    return (int)result;
}

double toDouble(const string& value) {
    char* end = NULL;
    double result = strtod(value.c_str(), &end);

    if (end == value.c_str() || *end != '\0')
        throw 1;

    return result;
}

string numberText(int value) {
    ostringstream out;
    out << value;
    return out.str();
}

string money(double v) {
    ostringstream out;
    out << fixed << setprecision(0) << v;
    return "Rs. " + out.str();
}

// ---------------------------------------------------------------------
// GDI drawing helpers
// ---------------------------------------------------------------------
HFONT makeFont(int px, int weight, const char* face) {
    return CreateFontA(
        -px, 0, 0, 0, weight,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE,
        face
    );
}

void createFonts() {
    hFont  = makeFont(16, FW_NORMAL, "Segoe UI");
    fTitle = makeFont(22, FW_BOLD,   "Segoe UI");
    fSub   = makeFont(13, FW_NORMAL, "Segoe UI");
    fB16   = makeFont(16, FW_BOLD,   "Segoe UI");
    fB14   = makeFont(14, FW_BOLD,   "Segoe UI");
    fB12   = makeFont(12, FW_BOLD,   "Segoe UI");
    fN12   = makeFont(12, FW_NORMAL, "Segoe UI");
    fRoom  = makeFont(18, FW_BOLD,   "Segoe UI");
    fMono  = makeFont(14, FW_NORMAL, "Consolas");
}

COLORREF shade(COLORREF c, int d) {
    int r = GetRValue(c) + d;
    int g = GetGValue(c) + d;
    int b = GetBValue(c) + d;

    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;

    return RGB(r, g, b);
}

// pct = how much of colour b is mixed in (0-100)
COLORREF mixColor(COLORREF a, COLORREF b, int pct) {
    int r = GetRValue(a) + (GetRValue(b) - GetRValue(a)) * pct / 100;
    int g = GetGValue(a) + (GetGValue(b) - GetGValue(a)) * pct / 100;
    int bl = GetBValue(a) + (GetBValue(b) - GetBValue(a)) * pct / 100;
    return RGB(r, g, bl);
}

void swapInts(int& a, int& b) {
    if (a > b) {
        int t = a;
        a = b;
        b = t;
    }
}

void box(HDC dc, int l, int t, int r, int b, COLORREF c) {
    swapInts(l, r);
    swapInts(t, b);

    RECT rc;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;

    HBRUSH br = CreateSolidBrush(c);
    FillRect(dc, &rc, br);
    DeleteObject(br);
}

void rrect(HDC dc, int l, int t, int r, int b, int rad,
           COLORREF fill, COLORREF border, int bw) {

    swapInts(l, r);
    swapInts(t, b);

    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = (bw > 0) ? CreatePen(PS_SOLID, bw, border)
                        : (HPEN)GetStockObject(NULL_PEN);

    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, pen);

    RoundRect(dc, l, t, r, b, rad, rad);

    SelectObject(dc, ob);
    SelectObject(dc, op);

    DeleteObject(br);
    if (bw > 0)
        DeleteObject(pen);
}

void circ(HDC dc, int cx, int cy, int r,
          COLORREF fill, COLORREF border, int bw) {

    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = (bw > 0) ? CreatePen(PS_SOLID, bw, border)
                        : (HPEN)GetStockObject(NULL_PEN);

    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, pen);

    Ellipse(dc, cx - r, cy - r, cx + r + 1, cy + r + 1);

    SelectObject(dc, ob);
    SelectObject(dc, op);

    DeleteObject(br);
    if (bw > 0)
        DeleteObject(pen);
}

void txt(HDC dc, HFONT f, COLORREF c, const string& s,
         int l, int t, int r, int b, UINT flags) {

    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);

    RECT rc;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;

    DrawTextA(dc, s.c_str(), -1, &rc, flags | DT_NOPREFIX);
}

// rounded label like "Road 1 (N)" in the reference picture
void pill(HDC dc, HFONT f, const string& s, int cx, int cy,
          COLORREF bg, COLORREF fg, COLORREF border) {

    SelectObject(dc, f);

    SIZE sz;
    GetTextExtentPoint32A(dc, s.c_str(), (int)s.size(), &sz);

    int w = sz.cx + 22;
    int h = sz.cy + 8;

    rrect(dc, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, h, bg, border, 2);
    txt(dc, f, fg, s, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void tree(HDC dc, int x, int y, int r) {
    circ(dc, x + 5, y + 7, r, RGB(78,140,68), RGB(78,140,68), 0);
    circ(dc, x, y, r, RGB(44,110,52), RGB(28,80,38), 2);
    circ(dc, x - r / 3, y - r / 3, r / 3, RGB(72,142,72), RGB(72,142,72), 0);
}

// ---------------------------------------------------------------------
// Owner-drawn coloured buttons (with hover + pressed + selected look)
// ---------------------------------------------------------------------
COLORREF buttonColor(int id) {

    switch (id) {

    case ID_REPORTS:    return C_BLUE;

    case ID_ADD:
    case ID_VIEW:
    case ID_SEARCH:     return C_TEAL;

    case ID_UPDATE:     return C_SLATE;
    case ID_DELETE:     return C_RED;

    case ID_ROOMS:
    case ID_ASSIGN:
    case ID_CHANGE:     return C_PURPLE;

    case ID_PAYMENT:
    case ID_FEE_REPORT: return C_ORANGE;

    case ID_SAVE:       return C_GREY;
    case ID_EXIT:       return C_NAVY;

    case IDOK:          return C_BLUE;
    case IDCANCEL:      return C_GREY;
    }

    return C_SLATE;
}

void drawButton(DRAWITEMSTRUCT* d) {

    HDC dc = d->hDC;
    RECT rc = d->rcItem;

    int l = rc.left, t = rc.top, r = rc.right, b = rc.bottom;

    box(dc, l, t, r, b, C_PANEL);

    COLORREF base = buttonColor((int)d->CtlID);

    bool pressed = (d->itemState & ODS_SELECTED) != 0;
    bool hover   = (d->hwndItem == hHover);
    bool active  = ((int)d->CtlID == g_activeId);

    if (hover)   base = shade(base, 22);
    if (pressed) base = shade(base, -25);

    int off = pressed ? 2 : 0;

    if (!pressed)
        rrect(dc, l + 1, t + 3, r - 1, b - 1, 12, shade(base, -55), shade(base, -55), 0);

    rrect(dc, l + 1, t + 1 + off, r - 1, b - 3 + off, 12,
          base,
          active ? RGB(15,30,60) : shade(base, -20),
          active ? 3 : 1);

    char buf[64];
    GetWindowTextA(d->hwndItem, buf, 64);

    txt(dc, fB14, C_WHITE, buf, l, t + off, r, b - 2 + off,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

LRESULT CALLBACK BtnProc(HWND h, UINT m, WPARAM w, LPARAM l) {

    switch (m) {

    case WM_MOUSEMOVE:

        if (hHover != h) {

            HWND old = hHover;
            hHover = h;

            if (old)
                InvalidateRect(old, NULL, FALSE);

            InvalidateRect(h, NULL, FALSE);

            TRACKMOUSEEVENT te;
            ZeroMemory(&te, sizeof(te));
            te.cbSize = sizeof(te);
            te.dwFlags = TME_LEAVE;
            te.hwndTrack = h;
            TrackMouseEvent(&te);
        }
        break;

    case WM_MOUSELEAVE:

        if (hHover == h) {
            hHover = NULL;
            InvalidateRect(h, NULL, FALSE);
        }
        break;

    case WM_SETCURSOR:

        SetCursor(LoadCursor(NULL, IDC_HAND));
        return TRUE;
    }

    return CallWindowProcA(oldBtnProc, h, m, w, l);
}

void addButton(HWND parent, const char* text, int id,
               int x, int y, int w, int h) {

    HWND b = CreateWindowA(
        "BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, w, h,
        parent,
        (HMENU)(INT_PTR)id,
        hInst,
        NULL
    );

    WNDPROC prev = (WNDPROC)SetWindowLongPtrA(b, GWLP_WNDPROC, (LONG_PTR)BtnProc);

    if (!oldBtnProc)
        oldBtnProc = prev;
}

// ---------------------------------------------------------------------
// Themed input window
// ---------------------------------------------------------------------
LRESULT CALLBACK InputProc(HWND, UINT, WPARAM, LPARAM);

void closeDialog(HWND hwnd) {
    hHover = NULL;
    EnableWindow(hMain, TRUE);
    DestroyWindow(hwnd);
}

string askInput(const string& prompt, const string& title = "Input") {

    inputValue.clear();
    g_prompt = prompt;

    if (!hPanelBrush)
        hPanelBrush = CreateSolidBrush(C_PANEL);

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));

    wc.lpfnWndProc = InputProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "HostelInputWindow";
    wc.hbrBackground = hPanelBrush;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    RegisterClassA(&wc);

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    DWORD ex = WS_EX_DLGMODALFRAME;

    RECT rc;
    rc.left = 0; rc.top = 0; rc.right = 400; rc.bottom = 168;
    AdjustWindowRectEx(&rc, style, FALSE, ex);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    RECT mr;
    GetWindowRect(hMain, &mr);

    int x = mr.left + ((mr.right - mr.left) - w) / 2;
    int y = mr.top + ((mr.bottom - mr.top) - h) / 2;

    EnableWindow(hMain, FALSE);

    HWND dlg = CreateWindowExA(
        ex,
        "HostelInputWindow",
        title.c_str(),
        style | WS_VISIBLE,
        x, y, w, h,
        hMain, NULL, hInst, NULL
    );

    if (!dlg) {
        EnableWindow(hMain, TRUE);
        return "";
    }

    MSG msg;
    int r = 1;

    while (IsWindow(dlg) && (r = GetMessage(&msg, NULL, 0, 0)) > 0) {

        // Enter = OK, Esc = Cancel
        if (msg.message == WM_KEYDOWN &&
            (msg.wParam == VK_RETURN || msg.wParam == VK_ESCAPE) &&
            (msg.hwnd == dlg || IsChild(dlg, msg.hwnd))) {

            PostMessage(dlg, WM_COMMAND,
                        (msg.wParam == VK_RETURN) ? IDOK : IDCANCEL, 0);
            continue;
        }

        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (r == 0)
        PostQuitMessage((int)msg.wParam);

    SetForegroundWindow(hMain);

    return inputValue;
}

LRESULT CALLBACK InputProc(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {

    switch (msg) {

    case WM_CREATE: {

        hInputEdit = CreateWindowExA(
            WS_EX_CLIENTEDGE,
            "EDIT",
            "",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            20, 84, 360, 28,
            hwnd, (HMENU)10, hInst, NULL
        );

        SendMessageA(hInputEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

        addButton(hwnd, "OK", IDOK, 206, 124, 84, 32);
        addButton(hwnd, "Cancel", IDCANCEL, 298, 124, 82, 32);

        SetFocus(hInputEdit);
        return 0;
    }

    case WM_PAINT: {

        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);

        // navy gradient strip
        for (int x = 0; x < 400; x += 4)
            box(dc, x, 0, x + 4, 46,
                mixColor(RGB(16,32,60), RGB(37,78,135), x * 100 / 400));

        box(dc, 0, 43, 400, 46, C_BLUE);

        txt(dc, fB16, C_WHITE, "SMART HOSTEL  -  INPUT",
            20, 0, 380, 43, DT_VCENTER | DT_SINGLELINE);

        txt(dc, hFont, C_TEXT, g_prompt,
            20, 54, 380, 80, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DRAWITEM:

        drawButton((DRAWITEMSTRUCT*)lp);
        return TRUE;

    case WM_COMMAND:

        if (LOWORD(wp) == IDOK) {

            char buf[1024];
            ZeroMemory(buf, sizeof(buf));

            GetWindowTextA(hInputEdit, buf, sizeof(buf));

            inputValue = buf;
            closeDialog(hwnd);

            return 0;
        }

        if (LOWORD(wp) == IDCANCEL) {

            inputValue.clear();
            closeDialog(hwnd);

            return 0;
        }

        break;

    case WM_CLOSE:

        inputValue.clear();
        closeDialog(hwnd);

        return 0;
    }

    return DefWindowProcA(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------
// Output + refresh
// ---------------------------------------------------------------------
void refreshUI() {

    if (hMain)
        RedrawWindow(hMain, NULL, NULL,
                     RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void showText(const string& text) {
    SetWindowTextA(hOutput, text.c_str());
    refreshUI();
}

void appendText(const string& text) {

    int len = GetWindowTextLengthA(hOutput);

    SendMessageA(hOutput, EM_SETSEL, len, len);

    SendMessageA(
        hOutput,
        EM_REPLACESEL,
        FALSE,
        (LPARAM)text.c_str()
    );
}

int askInt(const string& prompt, int minV, int maxV) {

    string s = askInput(prompt);

    if (s.empty())
        return -1;

    try {

        int v = toInt(s);

        if (v < minV || v > maxV)
            throw 1;

        return v;
    }
    catch (...) {

        MessageBoxA(
            hMain,
            "Please enter a valid number in the allowed range.",
            "Invalid input",
            MB_ICONWARNING
        );

        return -1;
    }
}

double askDouble(const string& prompt) {

    string s = askInput(prompt);

    if (s.empty())
        return -1;

    try {

        double v = toDouble(s);

        if (v < 0)
            throw 1;

        return v;
    }
    catch (...) {

        MessageBoxA(
            hMain,
            "Please enter a valid non-negative amount.",
            "Invalid input",
            MB_ICONWARNING
        );

        return -1;
    }
}

// ---------------------------------------------------------------------
// Lookups
// ---------------------------------------------------------------------
int studentIndex(int id) {

    for (int i = 0; i < (int)students.size(); ++i) {

        if (students[i].id == id && students[i].active)
            return i;
    }

    return -1;
}

int roomIndex(int number) {

    for (int i = 0; i < (int)rooms.size(); ++i) {

        if (rooms[i].roomNumber == number)
            return i;
    }

    return -1;
}

void initRooms() {

    if (!rooms.empty())
        return;

    for (int i = 0; i < MAX_ROOMS; ++i) {

        Room r;

        r.roomNumber = 101 + i;
        r.type = (i < 4) ? "Shared" : "Single";
        r.capacity = (i < 4) ? 3 : 1;
        r.monthlyRent = (i < 4) ? 8000 : 12000;
        r.occupied = 0;

        rooms.push_back(r);
    }
}

double totalPaid(int id) {

    double total = 0;

    for (size_t i = 0; i < fees.size(); ++i) {

        if (fees[i].studentId == id)
            total += fees[i].amountPaid;
    }

    return total;
}

// ---------------------------------------------------------------------
// SAVE / LOAD
// ---------------------------------------------------------------------
void saveData() {

    ofstream sf("students.txt");

    for (size_t i = 0; i < students.size(); ++i) {

        Student& s = students[i];

        sf << s.id << '|'
           << s.name << '|'
           << s.age << '|'
           << s.gender << '|'
           << s.department << '|'
           << s.semester << '|'
           << s.phone << '|'
           << s.address << '|'
           << s.roomNumber << '|'
           << s.active << '\n';
    }

    ofstream rf("rooms.txt");

    for (size_t i = 0; i < rooms.size(); ++i) {

        rf << rooms[i].roomNumber << '|'
           << rooms[i].type << '|'
           << rooms[i].capacity << '|'
           << rooms[i].monthlyRent << '|'
           << rooms[i].occupied << '\n';
    }

    ofstream ff("fees.txt");

    for (size_t i = 0; i < fees.size(); ++i) {

        ff << fees[i].studentId << '|'
           << fees[i].amountPaid << '|'
           << fees[i].date << '\n';
    }
}

void loadData() {

    string line;

    ifstream sf("students.txt");

    while (getline(sf, line) && students.size() < MAX_STUDENTS) {

        stringstream ss(line);

        Student s;
        string a, b, c, d, e, g;

        if (!getline(ss, a, '|') ||
            !getline(ss, s.name, '|') ||
            !getline(ss, b, '|') ||
            !getline(ss, g, '|') ||
            !getline(ss, s.department, '|') ||
            !getline(ss, c, '|') ||
            !getline(ss, s.phone, '|') ||
            !getline(ss, s.address, '|') ||
            !getline(ss, d, '|') ||
            !getline(ss, e))
            continue;

        try {

            s.id = toInt(a);
            s.age = toInt(b);
            s.gender = g.empty() ? 'U' : g[0];
            s.semester = toInt(c);
            s.roomNumber = toInt(d);
            s.active = (e == "1");

            students.push_back(s);

            if (s.id >= nextStudentId)
                nextStudentId = s.id + 1;
        }
        catch (...) {}
    }

    ifstream rf("rooms.txt");

    while (getline(rf, line)) {

        stringstream ss(line);

        Room r;
        string a, b, c, d, e;

        if (!getline(ss, a, '|') ||
            !getline(ss, b, '|') ||
            !getline(ss, c, '|') ||
            !getline(ss, d, '|') ||
            !getline(ss, e))
            continue;

        try {

            r.roomNumber = toInt(a);
            r.type = b;
            r.capacity = toInt(c);
            r.monthlyRent = toDouble(d);
            r.occupied = toInt(e);

            rooms.push_back(r);
        }
        catch (...) {}
    }

    ifstream ff("fees.txt");

    while (getline(ff, line)) {

        stringstream ss(line);

        Fee f;
        string a, b;

        if (!getline(ss, a, '|') ||
            !getline(ss, b, '|') ||
            !getline(ss, f.date))
            continue;

        try {

            f.studentId = toInt(a);
            f.amountPaid = toDouble(b);

            fees.push_back(f);
        }
        catch (...) {}
    }

    initRooms();
}

string studentDetails(const Student& s) {

    ostringstream o;

    o << "Student ID: " << s.id
      << "\r\nName: " << s.name
      << "\r\nAge: " << s.age
      << "\r\nGender: " << s.gender
      << "\r\nDepartment: " << s.department
      << "\r\nSemester: " << s.semester
      << "\r\nPhone: " << s.phone
      << "\r\nAddress: " << s.address
      << "\r\nRoom: ";

    if (s.roomNumber == 0)
        o << "Not assigned";
    else
        o << s.roomNumber;

    o << "\r\n";

    return o.str();
}

// ---------------------------------------------------------------------
// FEATURES (logic unchanged)
// ---------------------------------------------------------------------
void addStudent() {

    if (students.size() >= MAX_STUDENTS) {

        MessageBoxA(
            hMain,
            "Student storage is full.",
            "Hostel",
            MB_ICONWARNING
        );

        return;
    }

    Student s;

    s.id = nextStudentId++;

    s.name = askInput("Enter student name:");

    if (s.name.empty())
        return;

    s.age = askInt("Enter age (16-60):", 16, 60);

    if (s.age < 0)
        return;

    string g = askInput("Enter gender (M/F):");

    if (g.empty())
        return;

    s.gender = (char)toupper(g[0]);

    s.department = askInput("Enter department:");

    if (s.department.empty())
        return;

    s.semester = askInt("Enter semester (1-8):", 1, 8);

    if (s.semester < 0)
        return;

    s.phone = askInput("Enter phone number:");

    if (s.phone.empty())
        return;

    s.address = askInput("Enter address:");

    if (s.address.empty())
        return;

    s.roomNumber = 0;
    s.active = true;

    students.push_back(s);

    ostringstream o;

    o << "Student registered successfully.\r\n"
      << "Assigned Student ID: " << s.id;

    showText(o.str());

    saveData();
}

void viewStudents() {

    ostringstream o;

    o << "============ ALL ACTIVE STUDENTS ============\r\n";

    o << left
      << setw(7) << "ID"
      << setw(20) << "Name"
      << setw(6) << "Age"
      << setw(8) << "Gender"
      << setw(16) << "Department"
      << setw(7) << "Room"
      << "\r\n";

    o << string(64, '-') << "\r\n";

    int count = 0;

    for (size_t i = 0; i < students.size(); ++i) {

        if (students[i].active) {

            o << left
              << setw(7) << students[i].id
              << setw(20) << students[i].name.substr(0, 18)
              << setw(6) << students[i].age
              << setw(8) << students[i].gender
              << setw(16) << students[i].department.substr(0, 14);

            if (students[i].roomNumber == 0)
                o << setw(7) << "None";
            else
                o << setw(7) << students[i].roomNumber;

            o << "\r\n";

            ++count;
        }
    }

    o << "\r\nActive student count: " << count;

    showText(o.str());
}

void searchStudent() {

    int id = askInt("Enter student ID:", 1, 999999);

    if (id < 0)
        return;

    int i = studentIndex(id);

    if (i < 0)
        showText("Student not found.");
    else
        showText(studentDetails(students[i]));
}

void updateStudent() {

    int id = askInt("Enter student ID to update:", 1, 999999);

    if (id < 0)
        return;

    int i = studentIndex(id);

    if (i < 0) {

        showText("Student not found.");
        return;
    }

    string v;

    v = askInput("New name (leave blank to keep current):");

    if (!v.empty())
        students[i].name = v;

    v = askInput("New department (leave blank to keep current):");

    if (!v.empty())
        students[i].department = v;

    v = askInput("New phone (leave blank to keep current):");

    if (!v.empty())
        students[i].phone = v;

    showText(
        "Student information updated.\r\n\r\n" +
        studentDetails(students[i])
    );

    saveData();
}

void deleteStudent() {

    int id = askInt("Enter student ID to delete:", 1, 999999);

    if (id < 0)
        return;

    int i = studentIndex(id);

    if (i < 0) {

        showText("Student not found.");
        return;
    }

    if (MessageBoxA(
        hMain,
        "Are you sure you want to deactivate this student?",
        "Confirm delete",
        MB_YESNO | MB_ICONQUESTION
    ) != IDYES)
        return;

    if (students[i].roomNumber != 0) {

        int ri = roomIndex(students[i].roomNumber);

        if (ri >= 0 && rooms[ri].occupied > 0)
            --rooms[ri].occupied;
    }

    students[i].active = false;
    students[i].roomNumber = 0;

    showText("Student record marked inactive.");

    saveData();
}

void showRooms() {

    ostringstream o;

    o << "=============== ROOM MANAGEMENT ===============\r\n";

    o << left
      << setw(8) << "Room"
      << setw(10) << "Type"
      << setw(10) << "Capacity"
      << setw(10) << "Occupied"
      << setw(14) << "Monthly rent"
      << "Status\r\n";

    o << string(62, '-') << "\r\n";

    for (size_t i = 0; i < rooms.size(); ++i) {

        Room& r = rooms[i];

        string status = r.occupied == 0
            ? "Available"
            : (r.occupied >= r.capacity ? "Full" : "Partial");

        o << left
          << setw(8) << r.roomNumber
          << setw(10) << r.type
          << setw(10) << r.capacity
          << setw(10) << r.occupied
          << setw(14) << r.monthlyRent
          << status
          << "\r\n";
    }

    showText(o.str());
}

void assignRoom() {

    int id = askInt("Enter student ID:", 1, 999999);

    if (id < 0)
        return;

    int si = studentIndex(id);

    if (si < 0) {

        showText("Student not found.");
        return;
    }

    if (students[si].roomNumber != 0) {

        showText("This student already has a room. Use Change Room.");
        return;
    }

    showRooms();

    int rn = askInt("Enter room number (101-110):", 101, 110);

    if (rn < 0)
        return;

    int ri = roomIndex(rn);

    if (ri < 0) {

        showText("Invalid room.");
        return;
    }

    if (rooms[ri].occupied >= rooms[ri].capacity) {

        showText("This room is full.");
        return;
    }

    ++rooms[ri].occupied;
    students[si].roomNumber = rn;

    showText(
        "Room " + numberText(rn) +
        " assigned to student " + numberText(id) + "."
    );

    saveData();
}

void changeRoom() {

    int id = askInt("Enter student ID:", 1, 999999);

    if (id < 0)
        return;

    int si = studentIndex(id);

    if (si < 0) {

        showText("Student not found.");
        return;
    }

    if (students[si].roomNumber == 0) {

        showText("Student has no room. Use Assign Room.");
        return;
    }

    showRooms();

    int rn = askInt("Enter new room number (101-110):", 101, 110);

    if (rn < 0)
        return;

    int ni = roomIndex(rn);

    if (ni < 0 || rooms[ni].occupied >= rooms[ni].capacity) {

        showText("Invalid or full room.");
        return;
    }

    int oi = roomIndex(students[si].roomNumber);

    if (oi >= 0 && rooms[oi].occupied > 0)
        --rooms[oi].occupied;

    ++rooms[ni].occupied;

    students[si].roomNumber = rn;

    showText("Room changed successfully.");

    saveData();
}

void recordPayment() {

    if (fees.size() >= MAX_FEES) {

        showText("Fee record storage is full.");
        return;
    }

    int id = askInt("Enter student ID:", 1, 999999);

    if (id < 0)
        return;

    if (studentIndex(id) < 0) {

        showText("Student not found.");
        return;
    }

    double amount = askDouble("Enter payment amount (Rs.):");

    if (amount <= 0)
        return;

    string date = askInput("Enter payment date (e.g. 11-12-2026):");

    if (date.empty())
        return;

    Fee f;

    f.studentId = id;
    f.amountPaid = amount;
    f.date = date;

    fees.push_back(f);

    ostringstream o;

    o << fixed << setprecision(2)
      << "Payment recorded.\r\n"
      << "Total paid by student: Rs. "
      << totalPaid(id);

    showText(o.str());

    saveData();
}

void feeReport() {

    int id = askInt("Enter student ID:", 1, 999999);

    if (id < 0)
        return;

    int si = studentIndex(id);

    if (si < 0) {

        showText("Student not found.");
        return;
    }

    double rent = 0;

    int ri = roomIndex(students[si].roomNumber);

    if (ri >= 0)
        rent = rooms[ri].monthlyRent;

    double paid = totalPaid(id);

    ostringstream o;

    o << fixed << setprecision(2)
      << "FEE REPORT\r\n"
      << "Student: " << students[si].name
      << "\r\nStudent ID: " << id
      << "\r\nMonthly rent: Rs. " << rent
      << "\r\nTotal paid: Rs. " << paid
      << "\r\nOne-month balance: Rs. "
      << max(0.0, rent - paid);

    showText(o.str());
}

void reports() {

    int active = 0;
    int available = 0;
    int occupied = 0;

    double collected = 0;

    for (size_t i = 0; i < students.size(); ++i) {

        if (students[i].active)
            ++active;
    }

    for (size_t i = 0; i < rooms.size(); ++i) {

        if (rooms[i].occupied == 0)
            ++available;
        else
            ++occupied;
    }

    for (size_t i = 0; i < fees.size(); ++i)
        collected += fees[i].amountPaid;

    ostringstream o;

    o << fixed << setprecision(2)
      << "HOSTEL OVERVIEW\r\n\r\n"
      << "Hostel: " << HOSTEL_NAME
      << "\r\nActive students: " << active
      << "\r\nTotal rooms: " << rooms.size()
      << "\r\nAvailable rooms: " << available
      << "\r\nOccupied/partially occupied rooms: " << occupied
      << "\r\nTotal fee records: " << fees.size()
      << "\r\nTotal fees collected: Rs. " << collected;

    showText(o.str());
}

const char* actionName(int id) {

    switch (id) {
    case ID_ADD:        return "Add Student";
    case ID_VIEW:       return "View Students";
    case ID_SEARCH:     return "Search Student";
    case ID_UPDATE:     return "Update Student";
    case ID_DELETE:     return "Delete Student";
    case ID_ROOMS:      return "View Rooms";
    case ID_ASSIGN:     return "Assign Room";
    case ID_CHANGE:     return "Change Room";
    case ID_PAYMENT:    return "Record Payment";
    case ID_FEE_REPORT: return "Fee Report";
    case ID_REPORTS:    return "Dashboard";
    case ID_SAVE:       return "Save Records";
    }

    return "None yet";
}

// ---------------------------------------------------------------------
// Live statistics used by the graphics
// ---------------------------------------------------------------------
struct Stats {
    int total, active, housed;
    int sharedCap, sharedOcc, sharedRooms;
    int singleCap, singleOcc, singleRooms;
    int totalCap, totalOcc, freeRooms, payments;
    double collected, due, sharedRent, singleRent;
};

Stats calcStats() {

    Stats s;
    ZeroMemory(&s, sizeof(s));

    for (size_t i = 0; i < students.size(); ++i) {

        ++s.total;

        if (students[i].active) {

            ++s.active;

            if (students[i].roomNumber != 0)
                ++s.housed;
        }
    }

    for (size_t i = 0; i < rooms.size(); ++i) {

        Room& r = rooms[i];

        if (r.type == "Shared") {

            s.sharedCap += r.capacity;
            s.sharedOcc += r.occupied;

            if (s.sharedRooms == 0)
                s.sharedRent = r.monthlyRent;

            ++s.sharedRooms;
        }
        else {

            s.singleCap += r.capacity;
            s.singleOcc += r.occupied;

            if (s.singleRooms == 0)
                s.singleRent = r.monthlyRent;

            ++s.singleRooms;
        }

        s.totalCap += r.capacity;
        s.totalOcc += r.occupied;

        if (r.occupied == 0)
            ++s.freeRooms;
    }

    s.payments = (int)fees.size();

    for (size_t i = 0; i < fees.size(); ++i)
        s.collected += fees[i].amountPaid;

    for (size_t i = 0; i < students.size(); ++i) {

        if (!students[i].active || students[i].roomNumber == 0)
            continue;

        int ri = roomIndex(students[i].roomNumber);

        if (ri < 0)
            continue;

        double rent = rooms[ri].monthlyRent;
        double paid = totalPaid(students[i].id);

        if (rent > paid)
            s.due += rent - paid;
    }

    return s;
}

// 0 = free (green), 1 = partial (amber), 2 = full (red)
int occState(int occ, int cap) {

    if (cap <= 0 || occ <= 0)
        return 0;

    if (occ >= cap)
        return 2;

    return 1;
}

COLORREF stateColor(int s) {

    if (s == 0) return C_GREEN;
    if (s == 1) return C_AMBER;
    return C_RED;
}

// availability light for the whole hostel
int hostelLight(const Stats& st) {

    if (st.totalCap <= 0)
        return 0;

    int pct = st.totalOcc * 100 / st.totalCap;

    if (pct < 50)  return 0;
    if (pct < 100) return 1;
    return 2;
}

// ---------------------------------------------------------------------
// Scene drawing
// ---------------------------------------------------------------------
void person(HDC dc, int cx, int cy, COLORREF fill, COLORREF outline) {
    rrect(dc, cx - 8, cy - 1, cx + 9, cy + 12, 10, fill, outline, 1);
    circ(dc, cx, cy - 7, 5, fill, outline, 1);
}

void drawRoom(HDC dc, int idx, int l, int t, int w, int h) {

    if (idx >= (int)rooms.size()) {
        rrect(dc, l, t, l + w, t + h, 12, RGB(200,205,210), RGB(150,155,160), 2);
        return;
    }

    Room& r = rooms[idx];

    int st = occState(r.occupied, r.capacity);
    COLORREF col = stateColor(st);
    COLORREF fg = (st == 1) ? RGB(60,40,0) : C_WHITE;
    COLORREF edge = shade(col, -70);

    rrect(dc, l, t, l + w, t + h, 12, col, edge, 2);

    txt(dc, fRoom, fg, numberText(r.roomNumber),
        l, t + 6, l + w, t + 28, DT_CENTER | DT_SINGLELINE);

    txt(dc, fB12, fg, r.type,
        l, t + 28, l + w, t + 44, DT_CENTER | DT_SINGLELINE);

    int n = r.capacity;

    if (n > 4) n = 4;

    int step = 24;
    int startx = l + w / 2 - (n - 1) * step / 2;

    for (int i = 0; i < n; ++i) {

        COLORREF c = (i < r.occupied) ? C_WHITE : mixColor(col, C_WHITE, 30);
        person(dc, startx + i * step, t + 62, c, edge);
    }

    rrect(dc, l + w / 2 - 28, t + h - 28, l + w / 2 + 28, t + h - 10, 18,
          shade(col, -60), shade(col, -60), 0);

    txt(dc, fB12, C_WHITE,
        numberText(r.occupied) + " / " + numberText(r.capacity),
        l + w / 2 - 28, t + h - 28, l + w / 2 + 28, t + h - 10,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void drawLight(HDC dc, int x, int y, int state) {

    rrect(dc, x, y, x + 20, y + 46, 8, RGB(40,44,52), RGB(15,18,22), 2);

    COLORREF lit[3] = { RGB(235,60,60), RGB(250,190,40), RGB(60,210,120) };
    COLORREF dim[3] = { RGB(85,38,38),  RGB(90,75,30),   RGB(30,80,50)   };

    // top = red (state 2), middle = amber (1), bottom = green (0)
    int order[3] = { 2, 1, 0 };

    for (int i = 0; i < 3; ++i) {

        bool on = (order[i] == state);
        int k = (i == 0) ? 0 : (i == 1 ? 1 : 2);

        circ(dc, x + 10, y + 10 + i * 13, 5,
             on ? lit[k] : dim[k], RGB(15,18,22), 1);
    }
}

void drawVehicle(HDC dc, int type, int x, int y, bool right, COLORREF col) {

    int s = right ? 1 : -1;
    COLORREF glass = RGB(170,212,238);

    if (type == 0) {                        // car

        rrect(dc, x - 22, y - 10, x + 23, y + 11, 9, col, shade(col, -80), 1);
        box(dc, x + s * 4, y - 7, x + s * 13, y + 8, glass);
        box(dc, x - s * 14, y - 6, x - s * 9, y + 7, RGB(120,160,190));
        box(dc, x + s * 20, y - 8, x + s * 22, y - 5, RGB(255,240,150));
        box(dc, x + s * 20, y + 5, x + s * 22, y + 8, RGB(255,240,150));
    }
    else if (type == 1) {                   // truck

        rrect(dc, x - s * 30, y - 11, x + s * 9, y + 12, 3,
              RGB(228,230,235), RGB(140,145,150), 1);

        rrect(dc, x + s * 10, y - 10, x + s * 30, y + 11, 6,
              col, shade(col, -80), 1);

        box(dc, x + s * 22, y - 7, x + s * 27, y + 8, glass);
    }
    else {                                  // bike

        rrect(dc, x - 9, y - 3, x + 10, y + 4, 4,
              RGB(40,40,45), RGB(10,10,12), 1);

        box(dc, x + s * 7, y - 6, x + s * 8, y + 7, RGB(90,90,95));
        circ(dc, x + s, y, 4, col, shade(col, -80), 1);
    }
}

void drawScene(HDC dc, const Stats& st) {

    // ---- grass with soft tiles ----
    box(dc, 0, HEAD_H, SCENE_W, WIN_H, RGB(103,168,87));

    for (int ty = HEAD_H, row = 0; ty < WIN_H; ty += 56, ++row) {
        for (int tx = 0, col = 0; tx < SCENE_W; tx += 56, ++col) {

            if (((row + col) & 1) == 0)
                box(dc, tx, ty, min(tx + 56, SCENE_W), min(ty + 56, WIN_H),
                    RGB(97,161,82));
        }
    }

    // ---- trees ----
    static const int T[13][3] = {
        {100,120,24}, {180,100,18}, {330,118,26}, {385,132,18}, {520,150,20},
        {80,512,16},  {160,510,14}, {400,512,15}, {480,510,17},
        {40,650,22},  {100,656,16}, {470,652,18}, {525,650,22}
    };

    for (int i = 0; i < 13; ++i)
        tree(dc, T[i][0], T[i][1], T[i][2]);

    // ---- building pad ----
    rrect(dc, 24, 192, 536, 486, 6, RGB(192,192,186), RGB(140,140,135), 2);

    // ---- corridor (asphalt + blue "sensor" band + dashed line) ----
    box(dc, 38, 316, 522, 362, RGB(60,62,70));
    box(dc, 38, 320, 522, 358, RGB(46,92,122));

    for (int x = 44; x < 516; x += 24)
        box(dc, x, 338, x + 12, 340, C_WHITE);

    // ---- rooms ----
    for (int i = 0; i < 5; ++i) {

        int x = 38 + i * 98;

        drawRoom(dc, i, x, 200, 94, 112);
        box(dc, x + 35, 310, x + 59, 316, RGB(235,235,225));   // door

        drawRoom(dc, 5 + i, x, 366, 94, 112);
        box(dc, x + 35, 362, x + 59, 368, RGB(235,235,225));   // door
    }

    // ---- sidewalks + road ----
    box(dc, 0, 536, SCENE_W, 544, RGB(200,200,195));
    box(dc, 0, 614, SCENE_W, 622, RGB(200,200,195));
    box(dc, 0, 544, SCENE_W, 614, RGB(60,62,70));

    box(dc, 0, 548, SCENE_W, 550, C_WHITE);
    box(dc, 0, 608, SCENE_W, 610, C_WHITE);
    box(dc, 0, 577, SCENE_W, 579, RGB(240,200,40));
    box(dc, 0, 581, SCENE_W, 583, RGB(240,200,40));

    // ---- entrance path ----
    box(dc, 260, 486, 300, 544, RGB(70,72,80));

    for (int y = 490; y < 540; y += 14)
        box(dc, 279, y, 281, y + 8, RGB(240,200,40));

    // ---- availability traffic lights ----
    int light = hostelLight(st);

    drawLight(dc, 232, 488, light);
    drawLight(dc, 308, 488, light);

    // ---- moving vehicles ----
    struct Veh { int type; int off; int sp; int lane; COLORREF col; };

    static const Veh V[7] = {
        {0,   0, 260, 0, RGB(214,69,65)},
        {1, 300, 200, 0, RGB(240,172,35)},
        {2, 520, 330, 0, RGB(70,70,75)},
        {0, 120, 240, 1, RGB(37,99,210)},
        {1, 420, 190, 1, RGB(46,160,100)},
        {0, 560, 300, 1, RGB(235,235,235)},
        {2, 250, 350, 1, RGB(126,87,194)}
    };

    const int period = SCENE_W + 120;

    for (int i = 0; i < 7; ++i) {

        int p = (V[i].off + tick * V[i].sp / 100) % period;

        if (V[i].lane == 0)
            drawVehicle(dc, V[i].type, SCENE_W + 60 - p, 563, false, V[i].col);
        else
            drawVehicle(dc, V[i].type, p - 60, 595, true, V[i].col);
    }

    // ---- students walking in the corridor ----
    static const COLORREF WC[6] = {
        RGB(255,235,59), RGB(255,255,255), RGB(129,212,250),
        RGB(244,143,177), RGB(255,183,77), RGB(174,213,129)
    };

    int walkers = min(st.active, 14);
    const int range = 472;

    for (int i = 0; i < walkers; ++i) {

        int p = (i * 97 + tick * (8 + (i % 4) * 3) / 10) % (range * 2);
        int x = 44 + (p < range ? p : range * 2 - p);
        int y = (i % 2 == 0) ? 327 : 351;

        circ(dc, x, y, 5, WC[i % 6], RGB(30,40,50), 1);
    }

    // ---- compass ----
    circ(dc, 36, 96, 18, C_NAVY, C_WHITE, 2);
    txt(dc, fB16, C_WHITE, "N", 18, 78, 54, 114,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    // ---- occupancy gauge ----
    int pct = (st.totalCap > 0) ? st.totalOcc * 100 / st.totalCap : 0;
    COLORREF lc = stateColor(light);

    pill(dc, fB12, "Occupancy: " + numberText(pct) + "%", 470, 94,
         lc, (light == 1) ? RGB(60,40,0) : C_WHITE, C_WHITE);

    rrect(dc, 410, 112, 530, 120, 8, RGB(210,215,220), RGB(150,155,160), 1);

    if (pct > 0)
        rrect(dc, 410, 112, 410 + max(10, pct * 120 / 100), 120, 8, lc, lc, 0);

    // ---- labels ----
    pill(dc, fB14, "UNIVERSITY HOSTEL - BLOCK A", 280, 170, C_NAVY, C_WHITE, C_WHITE);
    pill(dc, fB12, "Corridor", 280, 339, C_NAVY, C_WHITE, C_WHITE);
    pill(dc, fB12, "MAIN GATE", 280, 516, C_NAVY, C_WHITE, C_WHITE);
    pill(dc, fB12, "University Road", 280, 640, C_NAVY, C_WHITE, C_WHITE);

    // ---- legend ----
    pill(dc, fB12, "Available", 195, 668, C_GREEN, C_WHITE, C_WHITE);
    pill(dc, fB12, "Partial",   280, 668, C_AMBER, RGB(60,40,0), C_WHITE);
    pill(dc, fB12, "Full",      358, 668, C_RED, C_WHITE, C_WHITE);
}

// ---------------------------------------------------------------------
// Right panel (cards, labels)
// ---------------------------------------------------------------------
struct Card {
    string title, badge, l1, l2;
    COLORREF col;
};

void buildCards(const Stats& s, Card* c) {

    // shared / single rooms
    for (int k = 0; k < 2; ++k) {

        int cap = (k == 0) ? s.sharedCap : s.singleCap;
        int occ = (k == 0) ? s.sharedOcc : s.singleOcc;
        int n   = (k == 0) ? s.sharedRooms : s.singleRooms;
        double rent = (k == 0) ? s.sharedRent : s.singleRent;

        int st = occState(occ, cap);

        c[k].title = (k == 0) ? "Shared Rooms" : "Single Rooms";
        c[k].badge = (st == 0) ? "AVAILABLE" : (st == 1 ? "PARTIAL" : "FULL");
        c[k].col = stateColor(st);
        c[k].l1 = "Beds: " + numberText(occ) + "/" + numberText(cap) +
                  " occupied | Free: " + numberText(cap - occ);
        c[k].l2 = numberText(n) + " rooms | Rent: " + money(rent) + " / month";
    }

    // students
    c[2].title = "Students";
    c[2].l1 = "Active: " + numberText(s.active) +
              " | Housed: " + numberText(s.housed) +
              " | No room: " + numberText(s.active - s.housed);
    c[2].l2 = "Total records stored: " + numberText(s.total);

    if (s.active == 0) {
        c[2].badge = "NO DATA";
        c[2].col = C_GREY;
    }
    else if (s.active == s.housed) {
        c[2].badge = "ALL HOUSED";
        c[2].col = C_GREEN;
    }
    else {
        c[2].badge = "PENDING";
        c[2].col = C_AMBER;
    }

    // fees
    c[3].title = "Fees";
    c[3].l1 = "Collected: " + money(s.collected) +
              " | Payments: " + numberText(s.payments);
    c[3].l2 = "Est. 1-month dues: " + money(s.due);

    if (s.due <= 0) {
        c[3].badge = "CLEAR";
        c[3].col = C_GREEN;
    }
    else {
        c[3].badge = "DUE";
        c[3].col = C_RED;
    }
}

void drawCard(HDC dc, const Card& c, int x, int y, int w, int h) {

    rrect(dc, x, y, x + w, y + h, 10, C_WHITE, RGB(214,220,230), 1);
    box(dc, x + 9, y + 10, x + 13, y + h - 10, c.col);

    txt(dc, fB14, C_TEXT, c.title,
        x + 22, y + 5, x + w - 100, y + 23, DT_SINGLELINE | DT_VCENTER);

    txt(dc, fN12, C_MUTED, c.l1,
        x + 22, y + 25, x + w - 6, y + 39, DT_SINGLELINE | DT_END_ELLIPSIS);

    txt(dc, fN12, C_MUTED, c.l2,
        x + 22, y + 39, x + w - 6, y + 53, DT_SINGLELINE | DT_END_ELLIPSIS);

    COLORREF bf = (c.col == C_AMBER) ? RGB(60,40,0) : C_WHITE;

    rrect(dc, x + w - 92, y + 7, x + w - 8, y + 27, 20, c.col, c.col, 0);
    txt(dc, fB12, bf, c.badge, x + w - 92, y + 7, x + w - 8, y + 27,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

void section(HDC dc, const string& s, int y) {

    box(dc, PX, y + 2, PX + 4, y + 18, C_BLUE);
    txt(dc, fB14, C_NAVY, s, PX + 12, y, PX + PW, y + 20,
        DT_SINGLELINE | DT_VCENTER);
}

void drawPanel(HDC dc, const Stats& st) {

    box(dc, SCENE_W, HEAD_H, WIN_W, WIN_H, C_PANEL);
    box(dc, SCENE_W, HEAD_H, SCENE_W + 2, WIN_H, RGB(190,198,210));

    section(dc, "1. OPERATIONS  (tap an action)", 70);

    // selected-action bar (like the "Selected: North Road" box)
    rrect(dc, PX, 294, PX + PW, 328, 10, RGB(232,240,255), C_BLUE, 2);

    string line = "Last action: " + g_lastAction +
                  "     |     Students: " + numberText(st.active) +
                  "     |     Free rooms: " + numberText(st.freeRooms);

    txt(dc, fB14, C_NAVY, line, PX, 294, PX + PW, 328,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    section(dc, "2. LIVE HOSTEL STATUS", 336);

    Card cards[4];
    buildCards(st, cards);

    for (int i = 0; i < 4; ++i)
        drawCard(dc, cards[i], PX + (i % 2) * 300, 358 + (i / 2) * 62, 290, 56);

    section(dc, "3. OUTPUT", 484);

    rrect(dc, PX, 504, PX + PW, 666, 10, C_WHITE, RGB(205,212,222), 1);
}

void paintAll(HDC dc) {

    Stats st = calcStats();

    // ---- gradient header ----
    for (int x = 0; x < WIN_W; x += 4)
        box(dc, x, 0, x + 4, HEAD_H,
            mixColor(RGB(16,32,60), RGB(37,78,135), x * 100 / WIN_W));

    box(dc, 0, HEAD_H - 3, WIN_W, HEAD_H, C_BLUE);

    txt(dc, fTitle, C_WHITE, "SMART HOSTEL MANAGEMENT",
        20, 6, 700, 34, DT_VCENTER | DT_SINGLELINE);

    txt(dc, fSub, RGB(170,195,230), "Students  |  Rooms  |  Fees  -  live hostel map with occupancy sensors",
        20, 34, 700, 54, DT_VCENTER | DT_SINGLELINE);

    txt(dc, fB16, C_WHITE, "Students: " + numberText(st.active),
        WIN_W - 300, 8, WIN_W - 20, 32, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // blinking status dot + RUNNING
    SelectObject(dc, fB12);

    SIZE sz;
    GetTextExtentPoint32A(dc, "RUNNING", 7, &sz);

    int tx = WIN_W - 20 - sz.cx;
    bool on = ((tick / 12) & 1) == 0;

    circ(dc, tx - 12, 43, 4, on ? RGB(60,210,120) : RGB(30,100,60),
         RGB(60,210,120), 1);

    txt(dc, fB12, RGB(60,210,120), "RUNNING",
        tx, 34, WIN_W - 20, 52, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    drawScene(dc, st);
    drawPanel(dc, st);
}

// ---------------------------------------------------------------------
// MAIN WINDOW
// ---------------------------------------------------------------------
struct BtnDef {
    const char* text;
    int id;
};

LRESULT CALLBACK MainProc(
    HWND hwnd,
    UINT msg,
    WPARAM wp,
    LPARAM lp
) {

    switch (msg) {

    case WM_CREATE: {

        createFonts();

        HDC sdc = GetDC(hwnd);
        memDC = CreateCompatibleDC(sdc);
        memBmp = CreateCompatibleBitmap(sdc, WIN_W, WIN_H);
        SelectObject(memDC, memBmp);
        ReleaseDC(hwnd, sdc);

        static const BtnDef defs[12] = {
            {"Dashboard",      ID_REPORTS},
            {"Add Student",    ID_ADD},
            {"View Students",  ID_VIEW},
            {"Search Student", ID_SEARCH},
            {"Update Student", ID_UPDATE},
            {"Delete Student", ID_DELETE},
            {"View Rooms",     ID_ROOMS},
            {"Assign Room",    ID_ASSIGN},
            {"Change Room",    ID_CHANGE},
            {"Record Payment", ID_PAYMENT},
            {"Fee Report",     ID_FEE_REPORT},
            {"Save Records",   ID_SAVE}
        };

        for (int i = 0; i < 12; ++i)
            addButton(hwnd, defs[i].text, defs[i].id,
                      PX + (i % 3) * 200, 92 + (i / 3) * 40, 190, 34);

        addButton(hwnd, "Exit", ID_EXIT, PX, 252, PW, 34);

        hOutput = CreateWindowExA(
            0,
            "EDIT",
            "Welcome to the Smart Hostel Management System.\r\n\r\n"
            "Pick an operation from the coloured buttons above.\r\n"
            "The map on the left updates live:\r\n"
            "  green = free room, amber = partly full, red = full.",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL |
            ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            PX + 10, 510, PW - 20, 150,
            hwnd, (HMENU)500, hInst, NULL
        );

        SendMessageA(hOutput, WM_SETFONT, (WPARAM)fMono, TRUE);

        SetTimer(hwnd, 1, 40, NULL);

        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {

        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);

        paintAll(memDC);

        BitBlt(dc,
               ps.rcPaint.left, ps.rcPaint.top,
               ps.rcPaint.right - ps.rcPaint.left,
               ps.rcPaint.bottom - ps.rcPaint.top,
               memDC,
               ps.rcPaint.left, ps.rcPaint.top,
               SRCCOPY);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_TIMER: {

        ++tick;

        RECT road = { 0, 536, SCENE_W, 622 };
        RECT corr = { 38, 316, 522, 362 };
        RECT dot  = { WIN_W - 220, 30, WIN_W, 56 };

        InvalidateRect(hwnd, &road, FALSE);
        InvalidateRect(hwnd, &corr, FALSE);
        InvalidateRect(hwnd, &dot, FALSE);

        return 0;
    }

    case WM_CTLCOLORSTATIC:

        if ((HWND)lp == hOutput) {

            SetTextColor((HDC)wp, C_TEXT);
            SetBkColor((HDC)wp, C_WHITE);

            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }
        break;

    case WM_DRAWITEM:

        drawButton((DRAWITEMSTRUCT*)lp);
        return TRUE;

    case WM_COMMAND: {

        int id = LOWORD(wp);

        if (lp == 0 || HIWORD(wp) != BN_CLICKED)
            break;

        g_activeId = id;
        g_lastAction = actionName(id);
        refreshUI();

        switch (id) {

        case ID_ADD:
            addStudent();
            break;

        case ID_VIEW:
            viewStudents();
            break;

        case ID_SEARCH:
            searchStudent();
            break;

        case ID_UPDATE:
            updateStudent();
            break;

        case ID_DELETE:
            deleteStudent();
            break;

        case ID_ROOMS:
            showRooms();
            break;

        case ID_ASSIGN:
            assignRoom();
            break;

        case ID_CHANGE:
            changeRoom();
            break;

        case ID_PAYMENT:
            recordPayment();
            break;

        case ID_FEE_REPORT:
            feeReport();
            break;

        case ID_REPORTS:
            reports();
            break;

        case ID_SAVE:
            saveData();
            showText("All records saved successfully.");
            break;

        case ID_EXIT:
            DestroyWindow(hwnd);
            break;
        }

        return 0;
    }

    case WM_CLOSE:

        saveData();
        DestroyWindow(hwnd);

        return 0;

    case WM_DESTROY:

        KillTimer(hwnd, 1);

        if (memDC)  DeleteDC(memDC);
        if (memBmp) DeleteObject(memBmp);

        PostQuitMessage(0);

        return 0;
    }

    return DefWindowProcA(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------
// PROGRAM ENTRY POINT
// ---------------------------------------------------------------------
int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE,
    LPSTR,
    int nCmdShow
) {

    hInst = hInstance;

    // crisp text on high-DPI screens (loaded dynamically for old compilers)
    HMODULE user32 = GetModuleHandleA("user32.dll");

    if (user32) {

        typedef BOOL (WINAPI *DpiFunc)(void);
        DpiFunc setDpi = (DpiFunc)GetProcAddress(user32, "SetProcessDPIAware");

        if (setDpi)
            setDpi();
    }

    INITCOMMONCONTROLSEX ic;

    ic.dwSize = sizeof(ic);
    ic.dwICC = ICC_WIN95_CLASSES;

    InitCommonControlsEx(&ic);

    loadData();

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));

    wc.lpfnWndProc = MainProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "HostelManagementMain";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hbrBackground = NULL;

    RegisterClassA(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                  WS_MINIMIZEBOX | WS_CLIPCHILDREN;

    RECT rc;
    rc.left = 0; rc.top = 0; rc.right = WIN_W; rc.bottom = WIN_H;
    AdjustWindowRect(&rc, style, FALSE);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    RECT wa;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0);

    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    if (x < wa.left) x = wa.left;
    if (y < wa.top)  y = wa.top;

    hMain = CreateWindowA(
        "HostelManagementMain",
        "Smart Hostel Management System",
        style | WS_VISIBLE,
        x, y, w, h,
        NULL, NULL, hInstance, NULL
    );

    if (!hMain)
        return 0;

    ShowWindow(hMain, nCmdShow);
    UpdateWindow(hMain);

    MSG msg;

    while (GetMessage(&msg, NULL, 0, 0) > 0) {

        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (hFont)
        DeleteObject(hFont);

    return (int)msg.wParam;
}
