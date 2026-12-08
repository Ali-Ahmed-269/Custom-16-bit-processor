// CSL-327 Lab Project - custom 16-bit processor
// Steps 1-6: constants, opcode table, assembler (pass 1 + 2), simulator, counters, csv + charts

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <map>
#include <cctype>
#include <cmath>
#include <filesystem>
using namespace std;

// ---------- group values (change here if needed) ----------
const int K = 14;          // opcode key (E in hex)
const int N = 9;           // loop count
const int M = 3;           // memory cost in cycles
const int MEM_SIZE = 256;

// instruction names in order, opcode = (K + index) % 16
string names[16] = {"HLT", "LDI", "LD", "ST", "LDX", "STX", "MOV", "ADD",
                    "SUB", "CMP", "JMP", "JZ", "JNZ", "JN", "XOR", "DEC"};

int opcodeOf(int index) {
    return (K + index) % 16;
}

// ---------- data filled by pass 1 ----------
vector<string> code;              // instruction lines (no labels, no comments)
map<string, int> labels;          // label name -> address
vector<int> dataAddr;             // DATA addresses
vector<int> dataVal;              // DATA values

// ---------- helper functions ----------
string trim(string s) {
    int start = 0;
    int end = s.size();
    while (start < end && isspace(s[start])) start++;
    while (end > start && isspace(s[end - 1])) end--;
    return s.substr(start, end - start);
}

string toUpper(string s) {
    for (int i = 0; i < (int)s.size(); i++) {
        s[i] = toupper(s[i]);
    }
    return s;
}

string toHex(int value, int width) {
    stringstream ss;
    ss << uppercase << hex << setw(width) << setfill('0') << value;
    return ss.str();
}

// ---------- pass 1 ----------
// finds labels, saves DATA values, collects the instruction lines
bool pass1(string filename) {
    ifstream file(filename);
    if (!file) {
        cout << "Cannot open file: " << filename << endl;
        return false;
    }

    string line;
    int lineNo = 0;
    int address = 0;

    while (getline(file, line)) {
        lineNo++;

        // remove comment
        size_t pos = line.find(';');
        if (pos != string::npos) {
            line = line.substr(0, pos);
        }
        line = toUpper(trim(line));
        if (line.empty()) continue;

        // DATA line, example: DATA 128: 16, 73
        if (line.substr(0, 5) == "DATA ") {
            size_t colon = line.find(':');
            if (colon == string::npos) {
                cout << "Line " << lineNo << ": DATA needs a colon" << endl;
                return false;
            }
            int addr = 0;
            try {
                addr = stoi(line.substr(5, colon - 5));
            } catch (...) {
                cout << "Line " << lineNo << ": bad DATA address" << endl;
                return false;
            }
            if (addr < 0 || addr >= MEM_SIZE) {
                cout << "Line " << lineNo << ": DATA address out of range" << endl;
                return false;
            }
            string rest = line.substr(colon + 1);
            for (int i = 0; i < (int)rest.size(); i++) {
                if (rest[i] == ',') rest[i] = ' ';
            }
            stringstream ss(rest);
            int value;
            while (ss >> value) {
                if (addr >= MEM_SIZE) {
                    cout << "Line " << lineNo << ": DATA goes past memory" << endl;
                    return false;
                }
                dataAddr.push_back(addr);
                dataVal.push_back(value);
                addr++;
            }
            continue;
        }

        // label, example: loop: ADD R1, R2
        size_t colon = line.find(':');
        if (colon != string::npos) {
            string label = trim(line.substr(0, colon));
            if (labels.count(label) > 0) {
                cout << "Line " << lineNo << ": label " << label << " used twice" << endl;
                return false;
            }
            labels[label] = address;
            line = trim(line.substr(colon + 1));
            if (line.empty()) continue;   // label alone on its line
        }

        // normal instruction
        code.push_back(line);
        address++;
    }
    return true;
}

// ---------- pass 2 ----------
vector<int> machine;              // machine code words, one per instruction

// register like R3 -> 3, returns -1 if bad
int getReg(string s) {
    if (s.size() == 2 && s[0] == 'R' && s[1] >= '0' && s[1] <= '7') {
        return s[1] - '0';
    }
    return -1;
}

// number or label -> value 0..255, returns -1 if bad
int getValue(string s) {
    if (labels.count(s) > 0) return labels[s];
    try {
        size_t used = 0;
        int v = stoi(s, &used);
        if (used != s.size()) return -1;
        if (v < 0 || v > 255) return -1;
        return v;
    } catch (...) {
        return -1;
    }
}

// instruction name -> index in names[], returns -1 if unknown
int findInstruction(string name) {
    for (int i = 0; i < 16; i++) {
        if (names[i] == name) return i;
    }
    return -1;
}

// builds the machine code for every instruction line
bool pass2() {
    for (int addr = 0; addr < (int)code.size(); addr++) {
        string line = code[addr];

        // split into name and operands
        for (int i = 0; i < (int)line.size(); i++) {
            if (line[i] == ',') line[i] = ' ';
        }
        stringstream ss(line);
        string name;
        ss >> name;
        vector<string> ops;
        string token;
        while (ss >> token) ops.push_back(token);

        int index = findInstruction(name);
        if (index == -1) {
            cout << "Address " << addr << ": unknown instruction " << name << endl;
            return false;
        }
        int op = opcodeOf(index);
        int word = 0;
        int count = ops.size();

        if (name == "HLT") {
            // no operands
            if (count != 0) { cout << "Address " << addr << ": HLT has no operands" << endl; return false; }
            word = op << 12;
        }
        else if (name == "LDI" || name == "LD" || name == "ST") {
            // immediate format: rd, value
            if (count != 2) { cout << "Address " << addr << ": " << name << " needs 2 operands" << endl; return false; }
            int rd = getReg(ops[0]);
            int value = getValue(ops[1]);
            if (rd == -1) { cout << "Address " << addr << ": bad register " << ops[0] << endl; return false; }
            if (value == -1) { cout << "Address " << addr << ": bad value " << ops[1] << endl; return false; }
            word = (op << 12) | (rd << 8) | value;
        }
        else if (name == "LDX" || name == "STX" || name == "MOV" || name == "ADD" ||
                 name == "SUB" || name == "CMP" || name == "XOR") {
            // register format: rd, rs
            if (count != 2) { cout << "Address " << addr << ": " << name << " needs 2 operands" << endl; return false; }
            int rd = getReg(ops[0]);
            int rs = getReg(ops[1]);
            if (rd == -1) { cout << "Address " << addr << ": bad register " << ops[0] << endl; return false; }
            if (rs == -1) { cout << "Address " << addr << ": bad register " << ops[1] << endl; return false; }
            word = (op << 12) | (rd << 8) | (rs << 4);
        }
        else if (name == "DEC") {
            // register format, only rd
            if (count != 1) { cout << "Address " << addr << ": DEC needs 1 operand" << endl; return false; }
            int rd = getReg(ops[0]);
            if (rd == -1) { cout << "Address " << addr << ": bad register " << ops[0] << endl; return false; }
            word = (op << 12) | (rd << 8);
        }
        else {
            // jumps: JMP, JZ, JNZ, JN
            if (count != 1) { cout << "Address " << addr << ": " << name << " needs 1 operand" << endl; return false; }
            int target = getValue(ops[0]);
            if (target == -1) { cout << "Address " << addr << ": bad label or address " << ops[0] << endl; return false; }
            word = (op << 12) | target;
        }

        machine.push_back(word);
    }
    return true;
}

// runs pass 1 and pass 2 on one file (clears old data first)
bool assemble(string filename) {
    code.clear();
    labels.clear();
    dataAddr.clear();
    dataVal.clear();
    machine.clear();
    if (!pass1(filename)) return false;
    return pass2();
}

// ---------- simulator ----------
int reg[8];                       // R0 to R7
int mem[MEM_SIZE];                // memory
bool written[MEM_SIZE];           // which memory words were written by ST / STX
int pc;                           // program counter
int flagZ, flagN;                 // flags

int memCost = M;                  // cycles for a memory instruction (can be changed)

// counters
int instrCount;
int cycles;
int memAccesses;
map<string, int> mix;             // how many times each instruction ran

void resetMachine() {
    for (int i = 0; i < 8; i++) reg[i] = 0;
    for (int i = 0; i < MEM_SIZE; i++) {
        mem[i] = 0;
        written[i] = false;
    }
    pc = 0;
    flagZ = 0;
    flagN = 0;
    instrCount = 0;
    cycles = 0;
    memAccesses = 0;
    mix.clear();
}

// copies machine code to memory from address 0 and DATA values to their places
bool loadProgram() {
    resetMachine();
    if ((int)machine.size() > MEM_SIZE) {
        cout << "Program is too big for memory" << endl;
        return false;
    }
    for (int i = 0; i < (int)machine.size(); i++) {
        mem[i] = machine[i];
    }
    for (int i = 0; i < (int)dataAddr.size(); i++) {
        if (dataAddr[i] < (int)machine.size()) {
            cout << "DATA at address " << dataAddr[i] << " is on top of the program" << endl;
            return false;
        }
        mem[dataAddr[i]] = dataVal[i] & 0xFFFF;
    }
    return true;
}

void setFlags(int result) {
    flagZ = (result == 0) ? 1 : 0;
    flagN = (result >> 15) & 1;
}

// opcode number -> index in names[]
int indexOfOpcode(int op) {
    for (int i = 0; i < 16; i++) {
        if (opcodeOf(i) == op) return i;
    }
    return -1;
}

// 0 = none, 1 = immediate (rd, value), 2 = register (rd, rs), 3 = jump, 4 = only rd
int formatOf(string name) {
    if (name == "HLT") return 0;
    if (name == "LDI" || name == "LD" || name == "ST") return 1;
    if (name == "JMP" || name == "JZ" || name == "JNZ" || name == "JN") return 3;
    if (name == "DEC") return 4;
    return 2;
}

// machine code word -> text, used in the trace (the simulator only has the hex)
string disassemble(int ir) {
    int index = indexOfOpcode((ir >> 12) & 0xF);
    string name = names[index];
    int rd = (ir >> 8) & 0xF;
    int rs = (ir >> 4) & 0xF;
    int value = ir & 0xFF;
    int format = formatOf(name);

    if (format == 0) return name;
    if (format == 1) return name + " R" + to_string(rd) + ", " + to_string(value);
    if (format == 2) return name + " R" + to_string(rd) + ", R" + to_string(rs);
    if (format == 3) return name + " " + to_string(value);
    return name + " R" + to_string(rd);
}

string dec2(int x) {
    return string(x < 10 ? "0" : "") + to_string(x);
}

// runs the program in memory until HLT
bool runProgram(bool trace) {
    bool halted = false;
    int steps = 0;

    while (!halted && steps < 10000) {
        steps++;

        // fetch
        if (pc < 0 || pc >= MEM_SIZE) {
            cout << "PC went outside memory" << endl;
            return false;
        }
        int startPc = pc;
        int ir = mem[pc];
        pc++;

        // decode
        int op = (ir >> 12) & 0xF;
        int rd = (ir >> 8) & 0xF;
        int rs = (ir >> 4) & 0xF;
        int value = ir & 0xFF;
        int index = indexOfOpcode(op);
        string name = names[index];
        int format = formatOf(name);
        if (rd > 7 || (format == 2 && rs > 7)) {
            cout << "Bad register in instruction " << toHex(ir, 4) << " at PC " << startPc << endl;
            return false;
        }

        // execute
        int cost = 1;
        int result = 0;

        if (name == "HLT") {
            halted = true;
        }
        else if (name == "LDI") {
            reg[rd] = value;
        }
        else if (name == "LD") {
            reg[rd] = mem[value];
            memAccesses++;
            cost = memCost;
        }
        else if (name == "ST") {
            mem[value] = reg[rd];
            written[value] = true;
            memAccesses++;
            cost = memCost;
        }
        else if (name == "LDX") {
            reg[rd] = mem[reg[rs] & 0xFF];
            memAccesses++;
            cost = memCost;
        }
        else if (name == "STX") {
            mem[reg[rs] & 0xFF] = reg[rd];
            written[reg[rs] & 0xFF] = true;
            memAccesses++;
            cost = memCost;
        }
        else if (name == "MOV") {
            reg[rd] = reg[rs];
        }
        else if (name == "ADD") {
            result = (reg[rd] + reg[rs]) & 0xFFFF;
            reg[rd] = result;
            setFlags(result);
        }
        else if (name == "SUB") {
            result = (reg[rd] - reg[rs]) & 0xFFFF;
            reg[rd] = result;
            setFlags(result);
        }
        else if (name == "CMP") {
            result = (reg[rd] - reg[rs]) & 0xFFFF;   // only the flags change
            setFlags(result);
        }
        else if (name == "XOR") {
            result = (reg[rd] ^ reg[rs]) & 0xFFFF;
            reg[rd] = result;
            setFlags(result);
        }
        else if (name == "DEC") {
            result = (reg[rd] - 1) & 0xFFFF;
            reg[rd] = result;
            setFlags(result);
        }
        else if (name == "JMP") {
            pc = value;
            cost = 2;
        }
        else if (name == "JZ") {
            if (flagZ == 1) { pc = value; cost = 2; }
        }
        else if (name == "JNZ") {
            if (flagZ == 0) { pc = value; cost = 2; }
        }
        else if (name == "JN") {
            if (flagN == 1) { pc = value; cost = 2; }
        }

        // counters
        instrCount++;
        cycles += cost;
        mix[name]++;

        // trace line
        if (trace) {
            cout << "Step " << dec2(steps) << "  PC " << dec2(startPc)
                 << "  IR " << toHex(ir, 4) << "  " << left << setw(12) << disassemble(ir) << right
                 << " R:";
            for (int i = 0; i < 8; i++) {
                cout << " " << toHex(reg[i], 4);
            }
            cout << "  Z" << flagZ << " N" << flagN << "  cycles " << cycles << endl;
        }
    }

    if (!halted) {
        cout << "Stopped: no HLT after 10000 steps" << endl;
        return false;
    }
    return true;
}

// memory words written by the program + counters
void printResults() {
    cout << endl << "Memory written by the program:" << endl;
    for (int i = 0; i < MEM_SIZE; i++) {
        if (written[i]) {
            int v = mem[i];
            int signedValue = (v >= 32768) ? v - 65536 : v;
            cout << "  mem[" << i << "] = " << toHex(v, 4) << " (" << signedValue << ")" << endl;
        }
    }

    cout << endl << "Performance:" << endl;
    cout << "  Instructions executed: " << instrCount << endl;
    cout << "  Total cycles:          " << cycles << endl;
    cout << "  CPI:                   " << fixed << setprecision(2) << (double)cycles / instrCount << endl;
    cout << "  Memory accesses:       " << memAccesses << endl;
    cout << "  Instruction mix:" << endl;
    for (map<string, int>::iterator it = mix.begin(); it != mix.end(); it++) {
        cout << "    " << left << setw(5) << it->first << right << it->second << endl;
    }
}

// ---------- csv files for the graphs ----------
const int PROGRAM_COUNT = 5;
string programTitle[PROGRAM_COUNT] = {"Program 1", "Program 2", "Program 2 optimized", "Program 3", "XOR demo"};
string programKey[PROGRAM_COUNT]   = {"p1", "p2", "p2_opt", "p3", "xor_demo"};

// ---------- charts: the program draws them itself (svg inside output/charts.html) ----------
int resInstr[PROGRAM_COUNT];            // instructions per program
int resCycles[PROGRAM_COUNT];           // cycles per program (M = 3)
map<string, int> resMix[PROGRAM_COUNT]; // instruction mix per program
int resLine[5][PROGRAM_COUNT];          // cycles for M = 1 to 5

string chartColors[16] = {"#4472C4", "#ED7D31", "#A5A5A5", "#FFC000", "#5B9BD5", "#70AD47",
                          "#9E480E", "#636363", "#997300", "#264478", "#43682B", "#7E3B1B",
                          "#C00000", "#7030A0", "#00B0F0", "#92D050"};

// number with one decimal, for the svg coordinates
string num(double x) {
    stringstream ss;
    ss << fixed << setprecision(1) << x;
    return ss.str();
}

// top value of the y axis: 5 equal steps, a bit above the biggest value
int niceMax(int maxValue) {
    int steps[8] = {1, 2, 5, 10, 20, 25, 50, 100};
    for (int i = 0; i < 8; i++) {
        if (5 * steps[i] > maxValue) return 5 * steps[i];
    }
    return (maxValue / 100 + 1) * 100;
}

void svgStart(ofstream& f, double w, double h) {
    f << "<svg width=\"" << num(w) << "\" height=\"" << num(h)
      << "\" xmlns=\"http://www.w3.org/2000/svg\" style=\"background:white\">\n";
}

void svgText(ofstream& f, double x, double y, string text, int size, string anchor, bool bold) {
    f << "<text x=\"" << num(x) << "\" y=\"" << num(y) << "\" font-size=\"" << size
      << "\" text-anchor=\"" << anchor << "\" font-family=\"Arial\"";
    if (bold) f << " font-weight=\"bold\"";
    f << ">" << text << "</text>\n";
}

// label under the x axis, on two lines if it is long
void svgAxisLabel(ofstream& f, double x, double y, string text) {
    size_t sp = text.rfind(' ');
    if (text.size() > 10 && sp != string::npos) {
        svgText(f, x, y, text.substr(0, sp), 12, "middle", false);
        svgText(f, x, y + 14, text.substr(sp + 1), 12, "middle", false);
    } else {
        svgText(f, x, y, text, 12, "middle", false);
    }
}

// y axis title (turned sideways)
void svgYTitle(ofstream& f, double centerY, string text) {
    f << "<text transform=\"rotate(-90 18 " << num(centerY) << ")\" x=\"18\" y=\"" << num(centerY)
      << "\" font-size=\"13\" text-anchor=\"middle\" font-family=\"Arial\">" << text << "</text>\n";
}

// bar chart: values[series][group], one bar per series in every group
void barChart(ofstream& f, string title, string yTitle, vector<string> groups,
              vector<string> seriesNames, vector<vector<int> > values) {
    double W = 640, H = 380;
    double left = 70, right = 20, top = 55, bottom = 75;
    double plotW = W - left - right;
    double plotH = H - top - bottom;
    int groupCount = groups.size();
    int seriesCount = seriesNames.size();

    int maxValue = 0;
    for (int s = 0; s < seriesCount; s++) {
        for (int g = 0; g < groupCount; g++) {
            if (values[s][g] > maxValue) maxValue = values[s][g];
        }
    }
    int ymax = niceMax(maxValue);

    svgStart(f, W, H);
    svgText(f, W / 2, 24, title, 16, "middle", true);

    // grid lines and y numbers
    for (int k = 0; k <= 5; k++) {
        double y = top + plotH - plotH * k / 5;
        f << "<line x1=\"" << num(left) << "\" y1=\"" << num(y) << "\" x2=\"" << num(left + plotW)
          << "\" y2=\"" << num(y) << "\" stroke=\"#dddddd\"/>\n";
        svgText(f, left - 8, y + 4, to_string(ymax * k / 5), 12, "end", false);
    }
    f << "<line x1=\"" << num(left) << "\" y1=\"" << num(top) << "\" x2=\"" << num(left)
      << "\" y2=\"" << num(top + plotH) << "\" stroke=\"black\"/>\n";
    f << "<line x1=\"" << num(left) << "\" y1=\"" << num(top + plotH) << "\" x2=\"" << num(left + plotW)
      << "\" y2=\"" << num(top + plotH) << "\" stroke=\"black\"/>\n";

    // bars
    double groupW = plotW / groupCount;
    double barArea = groupW * 0.7;
    double barW = barArea / seriesCount;
    for (int g = 0; g < groupCount; g++) {
        for (int s = 0; s < seriesCount; s++) {
            double h = plotH * values[s][g] / ymax;
            double x = left + g * groupW + (groupW - barArea) / 2 + s * barW;
            double y = top + plotH - h;
            f << "<rect x=\"" << num(x) << "\" y=\"" << num(y) << "\" width=\"" << num(barW - 2)
              << "\" height=\"" << num(h) << "\" fill=\"" << chartColors[s] << "\"/>\n";
            svgText(f, x + (barW - 2) / 2, y - 5, to_string(values[s][g]), 12, "middle", false);
        }
        svgAxisLabel(f, left + g * groupW + groupW / 2, top + plotH + 20, groups[g]);
    }

    svgYTitle(f, top + plotH / 2, yTitle);

    // legend (only when there is more than one series)
    if (seriesCount > 1) {
        for (int s = 0; s < seriesCount; s++) {
            double x = left + s * 150;
            f << "<rect x=\"" << num(x) << "\" y=\"34\" width=\"12\" height=\"12\" fill=\""
              << chartColors[s] << "\"/>\n";
            svgText(f, x + 18, 45, seriesNames[s], 12, "start", false);
        }
    }
    f << "</svg>\n";
}

// pie chart, colors are the same for the same instruction in every pie
void pieChart(ofstream& f, string title, vector<string> labels, vector<int> values) {
    double W = 430, H = 270;
    double cx = 110, cy = 150, r = 85;
    const double PI = 3.14159265358979;
    int count = labels.size();

    int total = 0;
    int used = 0;
    for (int i = 0; i < count; i++) {
        total += values[i];
        if (values[i] > 0) used++;
    }

    svgStart(f, W, H);
    svgText(f, W / 2, 24, title, 16, "middle", true);

    double angle = -PI / 2;
    for (int i = 0; i < count; i++) {
        if (values[i] == 0) continue;
        string color = chartColors[findInstruction(labels[i])];
        double fraction = (double)values[i] / total;
        if (used == 1) {
            f << "<circle cx=\"" << num(cx) << "\" cy=\"" << num(cy) << "\" r=\"" << num(r)
              << "\" fill=\"" << color << "\"/>\n";
        } else {
            double next = angle + fraction * 2 * PI;
            double x1 = cx + r * cos(angle), y1 = cy + r * sin(angle);
            double x2 = cx + r * cos(next), y2 = cy + r * sin(next);
            f << "<path d=\"M " << num(cx) << " " << num(cy) << " L " << num(x1) << " " << num(y1)
              << " A " << num(r) << " " << num(r) << " 0 " << (fraction > 0.5 ? 1 : 0) << " 1 "
              << num(x2) << " " << num(y2) << " Z\" fill=\"" << color << "\" stroke=\"white\"/>\n";
            angle = next;
        }
    }

    // legend with counts and percentages
    int row = 0;
    for (int i = 0; i < count; i++) {
        if (values[i] == 0) continue;
        double y = 70 + row * 22;
        int percent = (int)(100.0 * values[i] / total + 0.5);
        f << "<rect x=\"225\" y=\"" << num(y - 11) << "\" width=\"12\" height=\"12\" fill=\""
          << chartColors[findInstruction(labels[i])] << "\"/>\n";
        svgText(f, 244, y, labels[i] + "  " + to_string(values[i]) + "  (" + to_string(percent) + "%)",
                13, "start", false);
        row++;
    }
    f << "</svg>\n";
}

// line chart: values[series][point]
void lineChart(ofstream& f, string title, string xTitle, string yTitle, vector<string> xLabels,
               vector<string> seriesNames, vector<vector<int> > values) {
    double W = 720, H = 400;
    double left = 70, right = 190, top = 55, bottom = 70;
    double plotW = W - left - right;
    double plotH = H - top - bottom;
    int pointCount = xLabels.size();
    int seriesCount = seriesNames.size();

    int maxValue = 0;
    for (int s = 0; s < seriesCount; s++) {
        for (int p = 0; p < pointCount; p++) {
            if (values[s][p] > maxValue) maxValue = values[s][p];
        }
    }
    int ymax = niceMax(maxValue);

    svgStart(f, W, H);
    svgText(f, W / 2, 24, title, 16, "middle", true);

    for (int k = 0; k <= 5; k++) {
        double y = top + plotH - plotH * k / 5;
        f << "<line x1=\"" << num(left) << "\" y1=\"" << num(y) << "\" x2=\"" << num(left + plotW)
          << "\" y2=\"" << num(y) << "\" stroke=\"#dddddd\"/>\n";
        svgText(f, left - 8, y + 4, to_string(ymax * k / 5), 12, "end", false);
    }
    f << "<line x1=\"" << num(left) << "\" y1=\"" << num(top) << "\" x2=\"" << num(left)
      << "\" y2=\"" << num(top + plotH) << "\" stroke=\"black\"/>\n";
    f << "<line x1=\"" << num(left) << "\" y1=\"" << num(top + plotH) << "\" x2=\"" << num(left + plotW)
      << "\" y2=\"" << num(top + plotH) << "\" stroke=\"black\"/>\n";

    // x labels
    for (int p = 0; p < pointCount; p++) {
        double x = left + plotW * p / (pointCount - 1);
        svgText(f, x, top + plotH + 20, xLabels[p], 12, "middle", false);
    }
    svgText(f, left + plotW / 2, top + plotH + 45, xTitle, 13, "middle", false);
    svgYTitle(f, top + plotH / 2, yTitle);

    // one line for each series
    for (int s = 0; s < seriesCount; s++) {
        f << "<polyline fill=\"none\" stroke=\"" << chartColors[s] << "\" stroke-width=\"2\" points=\"";
        for (int p = 0; p < pointCount; p++) {
            double x = left + plotW * p / (pointCount - 1);
            double y = top + plotH - plotH * values[s][p] / ymax;
            f << num(x) << "," << num(y) << " ";
        }
        f << "\"/>\n";
        for (int p = 0; p < pointCount; p++) {
            double x = left + plotW * p / (pointCount - 1);
            double y = top + plotH - plotH * values[s][p] / ymax;
            f << "<circle cx=\"" << num(x) << "\" cy=\"" << num(y) << "\" r=\"4\" fill=\""
              << chartColors[s] << "\"/>\n";
        }
        // legend
        double ly = top + 15 + s * 24;
        f << "<rect x=\"" << num(left + plotW + 25) << "\" y=\"" << num(ly - 10)
          << "\" width=\"14\" height=\"14\" fill=\"" << chartColors[s] << "\"/>\n";
        svgText(f, left + plotW + 45, ly + 2, seriesNames[s], 12, "start", false);
    }
    f << "</svg>\n";
}

// builds the whole charts.html page from the saved results
void writeCharts(string filename) {
    ofstream f(filename);
    f << "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>CSL-327 Results</title>\n";
    f << "<style>body{font-family:Arial;margin:20px;background:#f4f4f4} div{margin-bottom:30px}</style>\n";
    f << "</head><body>\n";
    f << "<h1>CSL-327 Lab Project - Results (Group 18, M = " << M << ")</h1>\n";

    vector<string> titles(programTitle, programTitle + PROGRAM_COUNT);

    // 1) total cycles of all programs
    vector<vector<int> > cyclesAll(1, vector<int>(resCycles, resCycles + PROGRAM_COUNT));
    f << "<div>\n";
    barChart(f, "Total cycles per program", "Total cycles", titles, vector<string>(1, "Cycles"), cyclesAll);
    f << "</div>\n";

    // 2) Program 2 original vs optimized (index 1 and 2)
    vector<string> two;
    two.push_back("Program 2");
    two.push_back("Program 2 optimized");
    vector<string> kinds;
    kinds.push_back("Instructions");
    kinds.push_back("Cycles");
    vector<vector<int> > compare(2, vector<int>(2));
    compare[0][0] = resInstr[1];  compare[0][1] = resInstr[2];
    compare[1][0] = resCycles[1]; compare[1][1] = resCycles[2];
    f << "<div>\n";
    barChart(f, "Program 2: original vs optimized", "Count", two, kinds, compare);
    f << "</div>\n";

    // 3) instruction mix, one pie for each program
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        vector<string> labels;
        vector<int> values;
        for (map<string, int>::iterator it = resMix[i].begin(); it != resMix[i].end(); it++) {
            labels.push_back(it->first);
            values.push_back(it->second);
        }
        f << "<div>\n";
        pieChart(f, "Instruction mix: " + programTitle[i], labels, values);
        f << "</div>\n";
    }

    // 4) cycles when the memory cost M goes from 1 to 5
    vector<string> xLabels;
    for (int m = 1; m <= 5; m++) xLabels.push_back(to_string(m));
    vector<vector<int> > lineValues(PROGRAM_COUNT, vector<int>(5));
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        for (int m = 0; m < 5; m++) lineValues[i][m] = resLine[m][i];
    }
    f << "<div>\n";
    lineChart(f, "Total cycles vs memory cost M", "Memory cost M (cycles)", "Total cycles",
              xLabels, titles, lineValues);
    f << "</div>\n";

    f << "</body></html>\n";
}

// assembles and runs one program without the trace, with memory cost = cost
bool runQuiet(string key, int cost) {
    memCost = cost;
    if (!assemble("programs/" + key + ".asm")) return false;
    if (!loadProgram()) return false;
    return runProgram(false);
}

// runs all programs and writes the csv files into the output folder
bool runAll() {
    filesystem::create_directory("output");

    // 1) results.csv (bar chart) and mix_*.csv (pie charts), memory cost = M
    ofstream results("output/results.csv");
    results << "Program,Instructions,Cycles,CPI,MemoryAccesses" << endl;
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        if (!runQuiet(programKey[i], M)) return false;
        resInstr[i] = instrCount;
        resCycles[i] = cycles;
        resMix[i] = mix;
        results << programTitle[i] << "," << instrCount << "," << cycles << ","
                << fixed << setprecision(2) << (double)cycles / instrCount << ","
                << memAccesses << endl;

        ofstream mixFile("output/mix_" + programKey[i] + ".csv");
        mixFile << "Instruction,Count" << endl;
        for (map<string, int>::iterator it = mix.begin(); it != mix.end(); it++) {
            mixFile << it->first << "," << it->second << endl;
        }
    }
    results.close();

    // 2) cycles_vs_M.csv (line graph), memory cost 1 to 5
    ofstream lineFile("output/cycles_vs_M.csv");
    lineFile << "M";
    for (int i = 0; i < PROGRAM_COUNT; i++) {
        lineFile << "," << programTitle[i];
    }
    lineFile << endl;
    for (int m = 1; m <= 5; m++) {
        lineFile << m;
        for (int i = 0; i < PROGRAM_COUNT; i++) {
            if (!runQuiet(programKey[i], m)) return false;
            resLine[m - 1][i] = cycles;
            lineFile << "," << cycles;
        }
        lineFile << endl;
    }
    lineFile.close();
    writeCharts("output/charts.html");

    memCost = M;
    cout << "Done. Files are in the output folder:" << endl;
    cout << "  results.csv       (bar chart)" << endl;
    cout << "  mix_<name>.csv    (pie charts, one per program)" << endl;
    cout << "  cycles_vs_M.csv   (line graph)" << endl;
    cout << "  charts.html       (all charts, open it in a browser)" << endl;
    return true;
}

// ---------- main ----------
int main(int argc, char* argv[]) {
    string filename = "programs/p2.asm";
    if (argc > 1) filename = argv[1];

    cout << "Group 18 - Ali Ahmed Khan (016), M. Ammar Abdullah (073)" << endl;
    cout << "K = " << toHex(K, 1) << ", N = " << N << ", M = " << M << endl;
    cout << endl;

    // ./sim all  -> run every program and write the csv files
    if (filename == "all") {
        return runAll() ? 0 : 1;
    }

    // opcode table
    cout << "Opcode table:" << endl;
    for (int i = 0; i < 16; i++) {
        cout << "  " << left << setw(5) << names[i] << toHex(opcodeOf(i), 1) << endl;
    }
    cout << endl;

    // assembler
    if (!assemble(filename)) {
        return 1;
    }
    cout << "Assembled " << filename << endl;
    cout << "Labels:" << endl;
    for (map<string, int>::iterator it = labels.begin(); it != labels.end(); it++) {
        cout << "  " << it->first << " = " << it->second << endl;
    }
    cout << "DATA:" << endl;
    for (int i = 0; i < (int)dataAddr.size(); i++) {
        cout << "  memory[" << dataAddr[i] << "] = " << dataVal[i] << endl;
    }
    cout << "Listing (" << machine.size() << " instructions):" << endl;
    for (int i = 0; i < (int)machine.size(); i++) {
        cout << "  " << dec2(i) << "  " << toHex(machine[i], 4) << "  " << code[i] << endl;
    }
    cout << endl;

    // simulator
    if (!loadProgram()) {
        return 1;
    }
    cout << "Running (trace):" << endl;
    if (!runProgram(true)) {
        return 1;
    }
    printResults();
    return 0;
}