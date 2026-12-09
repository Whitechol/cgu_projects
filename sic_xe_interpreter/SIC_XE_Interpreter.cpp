#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <cctype> //for ::isspace
#include <cstdint> // for uint8_t
#include <queue>
#include <unordered_map>
#include <algorithm> //for find_if_not
#include <unordered_set>
#include <limits>
#include <utility>
#include <queue>

using namespace std;

//----資料結構區----

//暫存器
static unordered_map<string, uint64_t> reg = {
    {"A", 0},
    {"X", 0},
    {"L", 0},
    {"B", 0},
    {"S", 0},
    {"T", 0},
    {"F", 0},
    {"PC", 0},
    {"SW", 0}
};

constexpr int MEM_SIZE = 1 << 20; // 1MB
static vector<uint8_t> memory(MEM_SIZE); //模擬記憶體

static vector<string> lines; //儲存load進來的指令
static string lab, opc, opr; //目前行數指令

//儲存指令和格式
static unordered_map<std::string, short> optab = {
    {"ADD", 3},
    {"ADDF", 3},
    {"ADDR", 2},
    {"AND", 3},
    {"CLEAR", 2},
    {"COMP", 3},
    {"COMPF", 3},
    {"COMPR", 2},
    {"DIV", 3},
    {"DIVF", 3},
    {"DIVR", 2},
    {"FIX", 1},
    {"FLOAT", 1},
    {"HIO", 1},
    {"J", 3},
    {"JEQ", 3},
    {"JGT", 3},
    {"JLT", 3},
    {"JSUB", 3},
    {"LDA", 3},
    {"LDB", 3},
    {"LDCH", 3},
    {"LDF", 3},
    {"LDL", 3},
    {"LDS", 3},
    {"LDT", 3},
    {"LDX", 3},
    {"MUL", 3},
    {"MULR", 2},
    {"OR", 3},
    {"RD", 3},
    {"RSUB", 3},
    {"SHIFTL", 2},
    {"SHIFTR", 2},
    {"STA", 3},
    {"STB", 3},
    {"STCH", 3},
    {"STF", 3},
    {"STL", 3},
    {"STS", 3},
    {"STSW", 3},
    {"STT", 3},
    {"STX", 3},
    {"SUB", 3},
    {"SUBR", 2},
    {"SVC", 2},
    {"TD", 3},
    {"TIO", 1},
    {"TIX", 3},
    {"TIXR", 2},
    {"WD", 3}
};

//儲存符號位址和長度
static unordered_map<string, int> symtab;
static unordered_map<string, int> symlen;

//紀錄位址所在行數和該位址指令所佔空間(方便跳躍指令)
static unordered_map<int, pair<int, int>> addr_line;

//組譯器指引
static unordered_set<string> directive{
    "START",
    "END",
    "BYTE",
    "WORD",
    "RESB",
    "RESW",
    "BASE",
    "NOBASE",
    "EQU",
    "ORG",
    "LTORG",
    "CSECT",
    "USE",
    "EXTDEF",
    "EXTREF",
};

bool running = true; //編譯器狀態

//模擬Device(TD, RD, WD)
struct Device
{
    bool isReady;
    queue<uint8_t> buffer;
    Device() : isReady(true){}
};

static Device devices[250];
static int cur_device;


//----一般函式----

void toUpper(string &s) {
    for (char &c : s) c = toupper(c);
}

//去除字串前後空白
string trim(const string& str) {
    auto start = find_if_not(str.begin(), str.end(), ::isspace);

    auto end = find_if_not(str.rbegin(), str.rend(), ::isspace).base();

    if (start >= end) return "";

    return string(start, end);
}

//建立symtab
void buildSymtab() {
    int locctr = 0;
    int pre_loc = 0;
    for (int i = 0; i < lines.size(); i++) {
        string cur_line = trim(lines[i]);
        toUpper(cur_line);
        if (cur_line == "" || cur_line[0] == '.') continue;

        //讀取label、opcode、operand
        stringstream line(cur_line);
        string first, second, third;
        line >> first >> second >> third;

        if (optab.find(second) == optab.end() && !directive.count(second) && second[0] != '+') { //沒label的情況
            lab = "";
            opc = first;
            opr = second;
        }
        else {
            lab = first;
            opc = second;
            opr = third;
        }

        if (opc == "START") { //start 設定locctr初始值
            locctr = stoi(opr, nullptr, 16);
            continue;
        }

        if (lab != "") {
            symtab[lab] = locctr;
        }

        pre_loc = locctr;
        //判斷locctr的值
        if (opc[0] == '+') locctr += 4;
        else if(optab.find(opc) != optab.end()) locctr += optab[opc];
        else if (opc == "RESW") locctr += 3*stoi(opr);
        else if (opc == "RESB") locctr += stoi(opr);
        else if (opc == "WORD") {
            int num = stoi(opr);
            memory[locctr++] = (num >> 16) & 0xFF;
            memory[locctr++] = (num >> 8) & 0xFF;
            memory[locctr++] = num & 0xFF;
        }
        else if (opc == "BYTE") {
            if (opr[0] == 'C' && opr[1] == '\'' && opr[opr.length()-1] == '\'') {
                opr = opr.substr(opr.find("'") + 1, opr.rfind("'") - opr.find("'") - 1); //取出引號內容
                for (char a : opr) memory[locctr++] = (int)a; //寫入memory;
            }
            if (opr[0] == 'X' && opr[1] == '\'' && opr[opr.length()-1] == '\'') {
                opr = opr.substr(opr.find("'") + 1, opr.rfind("'") - opr.find("'") - 1); //取出引號內容
                int num = stoi(opr, nullptr, 16);
                int numBytes = opr.length() / 2;
                for (int i = numBytes - 1; i >= 0; i--) {
                    memory[locctr++] = (num >> (i * 8)) & 0xFF;
                }
                symlen[lab] = locctr - pre_loc;
            }
        }

        if (opc != "BASE" || opc != "END") {
            addr_line[pre_loc] = {i, locctr - pre_loc};
        }
    }
}

//把暫存器存進指定為址
void storeRegisterToMemory(uint64_t value, int address) {
    memory[address] = (value >> 16) & 0xFF;
    memory[address + 1] = (value >> 8) & 0xFF;
    memory[address + 2] = value & 0xFF;
}

//判斷SW的值
void compare(uint64_t r1, uint64_t r2) {
    if (r1 < r2) reg["SW"] = -1;
    else if (r1 == r2) reg["SW"] = 0;
    else if (r1 > r2) reg["SW"] = 1;
}

//----解譯器指令函式----

void load(const string &filename) {
    ifstream file(filename);
    if (!file) {
        cerr << "無法開啟檔案: " << filename << "\n";
        return;
    }
    string tmp;
    while (getline(file, tmp)) lines.push_back(tmp);
    cout << "載入完成\n";
    file.close();
}

void save(const string &filename) {
    ofstream file(filename);
    if (!file) {
        cerr << "無法儲存檔案: " << filename << "\n";
        return;
    }

    for (auto i : lines) file << i << '\n';
    cout << "儲存完成\n";
    file.close();
}

void list(int start = 0, int end = 255) {
    for (int i = 0; i < lines.size(); i++) cout << i+1 << '\t' << lines[i] << endl;
}

void edit(int line_num) {
    string act, new_line;

    cout << lines[line_num] << endl;
    cout << "在下一行插入:[INSERT]\n修改:[CHANGE]\n刪除該行:[DELETE]\n取消:[CANCEL]\n請輸入指令:";
    cin >> act;
    toUpper(act);
    while (act != "INSERT" && act != "CHANGE" && act != "DELETE" && act != "CANCEL") {
        cerr << "未知指令，請再輸入一次:";
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cin >> act;
    }

    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    if (act == "CANCEL") return;
    else if (act == "INSERT") {
        cout << "insert>>";
        getline(cin, new_line);
        lines.insert(lines.begin() + line_num, new_line);
        cout << "已新增\n";
    }
    else if (act == "CHANGE") {
        cout << "change>>";
        getline(cin, new_line);
        lines[line_num] = new_line;
        cout << "已修改\n";
    }
    else if (act == "DELETE") {
        lines.erase(lines.begin() + line_num);
        cout << "已刪除\n";
    }
    else if (act == "CANCEL") return;
    return;
}

void run(char mode) {
    buildSymtab(); //先建立symtab

    cout << hex;
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    if (mode == 'y') cout << "enter下一步，輸入stop中斷:\n";
    //再開始模擬執行
    for (int i = 0; i < lines.size(); i++) {
        string cur_line = trim(lines[i]);
        toUpper(cur_line);
        if (cur_line == "" || cur_line[0] == '.') continue;

        //讀取label、opcode、operand
        stringstream line(cur_line);
        string first, second, third;
        line >> first >> second >> third;

        if (optab.find(second) == optab.end() && !directive.count(second) && second[0] != '+') { //沒label的情況
            lab = "";
            opc = first;
            opr = second;
        }
        else {
            lab = first;
            opc = second;
            opr = third;
        }
        bool isFormatFour = false;
        if (opc[0] == '+') {
            opc = opc.substr(1);
            isFormatFour = true;
        }

        if (opc == "START") reg["PC"] = stoi(opr, nullptr, 16);

        //判斷運算元位址，與裡面的值，和PC
        int addr;
        uint64_t val;
        if (optab[opc] == 3 || isFormatFour) {
            reg["PC"] += (isFormatFour) ? 4 : 3;
            if (opr[0] == '#') { //立即定址
                opr = opr.substr(1);
                if (symtab.find(opr) == symtab.end()) val = stoi(opr);
                else val = symtab[opr];
            }
            else if (opr[0] == '@') { //間接定址
                opr = opr.substr(1);
                addr = symtab[opr];
                val = (memory[addr] << 16) | (memory[addr + 1] << 8) | memory[addr + 2];
            }
            else {
                if (opr.find(",X") != string::npos) { //索引定址
                    opr = opr.substr(0, opr.find(",X"));
                    addr = symtab[opr] + reg["X"]*3;
                }
                else { //簡單定址
                    addr = symtab[opr];
                }
                if (symlen.find(opr) != symlen.end()) {
                    int cnt = 0;
                    for (int i = symlen[opr] - 1; i >= 0; i--) {
                        val |= memory[addr + cnt] << 8*i;
                        cnt++;
                    }
                }
                else val = (memory[addr] << 16) | (memory[addr + 1] << 8) | memory[addr + 2];
            }
        }
        else reg["PC"] += optab[opc];

        //一般指令
        if (opc[0] == 'L' && opc[1] == 'D') { //load指令
            opc = opc.substr(2);
            if (opc == "CH") {
                reg["A"] = (reg["A"] & 0xFFFF00) | memory[addr];
            }
            else reg[opc] = val;
        }
        else if (opc[0] == 'S' && opc[1] == 'T') { //store指令
            opc = opc.substr(2);
            if (opc == "CH") {
                memory[addr] = reg["A"] & 0xFF;
            }
            else storeRegisterToMemory(reg[opc], addr);
        }
        else if (opc == "CLEAR") { //clear
            reg[opr] = 0;
        }
        else if (opc == "ADD") reg["A"] += val;
        else if (opc == "SUB") reg["A"] -= val;
        else if (opc == "MUL") reg["A"] *= val;
        else if (opc == "DIV") reg["A"] /= val;
        else if (opc == "ADDR" || opc == "SUBR" || opc == "MULR" || opc == "DIVR" || opc == "COMPR" || opc == "SHIFTL" || opc == "SHIFTR") { //兩個運算元的指令
            string r1 = opr.substr(0, opr.find(','));
            string r2 = opr.substr(opr.find(',') + 1);
            if (opc == "ADDR") reg[r2] = reg[r1] + reg[r2];
            else if (opc == "SUBR") reg[r2] = reg[r1] - reg[r2];
            else if (opc == "MULR") reg[r2] = reg[r1] * reg[r2];
            else if (opc == "DIVR") reg[r2] = reg[r1] / reg[r2];
            else if (opc == "COMPR") {
                compare(reg[r1], reg[r2]);
            }
            else if (opc == "SHIFTL") reg[r1] = (reg[r1] << stoi(r2)) & 0xFFFFFF; //左移
            else if (opc == "SHIFTR") reg[r1] = (reg[r1] >> stoi(r2)) & 0xFFFFFF; //右移
        }
        else if (opc == "COMP") compare(reg["A"], val);
        else if (opc == "TIX") {
            reg["X"]++;
            compare(reg["X"], val);
        }
        else if (opc == "TIXR") {
            reg["X"]++;
            compare(reg["X"], reg[opr]);
        }
        else if (opc == "TD") {
            cur_device = memory[addr];
            if (devices[cur_device].isReady) reg["SW"] = 1;
            else reg["SW"] = 0;
        }
        else if (opc == "RD") {
            uint8_t a = devices[cur_device].buffer.front();
            devices[cur_device].buffer.pop();
            reg["A"] = (reg["A"] & 0xFFFFFFFFFFFFFF00ULL) | a; //寫入暫存器A的最右邊 1 Byte
        }
        else if (opc == "WD") {
            uint8_t a = reg["A"] & 0xFF;
            devices[cur_device].buffer.push(a);
        }

        //跳躍指令
        if (opc == "JSUB") { //跳到副程式
            reg["L"] = reg["PC"];
            reg["PC"] = addr;
            i = addr_line[addr].first - 1;
        }
        else if (opc == "RSUB") { //從副程式返回
            reg["PC"] = reg["L"];
            i = addr_line[reg["PC"]].first - 1;
        }
        else if (opc == "J") {
            reg["PC"] = addr;
            i = addr_line[addr].first - 1;
        }
        else if (opc == "JEQ") {
            if (reg["SW"] == 0) {
                reg["PC"] = addr;
                i = addr_line[addr].first - 1;
            }
        }
        else if (opc == "JGT") {
            if (reg["SW"] == 1) {
                reg["PC"] = addr;
                i = addr_line[addr].first - 1;
            }
        }
        else if (opc == "JLT") {
            if (reg["SW"] == -1) {
                reg["PC"] = addr;
                i = addr_line[addr].first - 1;
            }
        }

        //印出結果
        cout << lines[i] << '\n';
        cout << "A:" << reg["A"] << ", X:" << reg["X"] << ", L:" << reg["L"] << ", B:" << reg["B"]
             << ", T:" << reg["T"] << ", S:" << reg["S"] << ", F:" << reg["F"] << ", PC:" << reg["PC"]  << ", SW:";
        if (reg["SW"] == -1) cout << 0xFFFFFF;
        else cout << reg["SW"];
        cout << endl;

        //是否為trace mode
        string cmd;
        if (mode == 'y') {
            getline(cin, cmd);
            toUpper(cmd);
            if (cmd == "STOP" || (opc == "RSUB" && reg["L"] == 0)) {
                cout << dec;
                return;
            }
        }
        
    }
    cout << dec;
    return;
}

//-------解譯器指令-------

void repl() {
    string line;
    while (running) {
        cout << "SICXE>> ";
        getline(cin, line);
        istringstream iss(line);
        string cmd;
        iss >> cmd;
        toUpper(cmd);

        if (cmd == "LOAD") {
            string filename;
            iss >> filename;
            load(filename);
        }
        else if (cmd == "SAVE") {
            string filename;
            iss >> filename;
            save(filename);
        }
        else if (cmd == "CLEAR" || cmd == "NEW") {
            lines.clear();
            memory.clear();
            symtab.clear();
            addr_line.clear();
            cout << "記憶體已清空\n";
        }
        else if (cmd == "LIST") {
            int start = 0, end = 255;
            iss >> hex >> start >> end;
            list(start, end);
        }
        else if (cmd == "EDIT") {
            int line_num;
            iss >> line_num;
            line_num -= 1;
            edit(line_num);
        }
        else if (cmd == "RUN") {
            char mode;
            cout << "是否使用trace mode(y/n):";
            cin >> mode;
            if (mode == 'Y') mode = 'y';
            if (mode == 'N') mode = 'n';
            if (mode == 'y' || mode == 'n') run(mode);
        }
        else if (cmd == "HELP") {
            cout << "載入檔案:[LOAD] -file name-\n" <<
                    "儲存檔案:[SAVE] -file name-\n" <<
                    "清除記憶體:[CLEAR/NEW]\n" <<
                    "檔案預覽:[LIST]\n" <<
                    "編輯檔案:[EDIT] -line number-\n" <<
                    "模擬執行:[RUN]\n" <<
                    "退出:[EXIT]\n";
        }
        else if (cmd == "EXIT") {
            running = false;
        }
        else {
            cerr << "未知指令: " << cmd << "\n";
        }
    }
}

//-------main-------

int main() {
    string F1 = "Hello World!";
    for (char a : F1) devices[241].buffer.push(static_cast<uint8_t>(a)); //0xF1 = 241

    cout << "歡迎使用 SIC/XE 解譯器！輸入 HELP 查看指令詳情\n";
    repl();
    return 0;
}