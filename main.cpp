#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <unordered_map>
#include <string>
#include <algorithm>
#include <cstdint>

using namespace std;

// 哈夫曼树节点结构体（等价于无方法的类，存储核心数据）
struct HuffmanNode {
    unsigned char ch;      // 叶子节点存储的字符（0-255）; 非叶子为 0
    uint32_t freq;         // 字符出现频率/节点权重（固定宽度）
    int id;                // 用于在频率相同时保持合并顺序稳定
    HuffmanNode* left;     // 左子节点指针
    HuffmanNode* right;    // 右子节点指针

    // 叶子节点构造
    HuffmanNode(unsigned char c, uint32_t f, int _id) : ch(c), freq(f), id(_id), left(nullptr), right(nullptr) {}
    // 合并节点构造，id 取子节点 id 的较小者
    HuffmanNode(uint32_t f, HuffmanNode* l, HuffmanNode* r) : ch(0), freq(f), id(0), left(l), right(r) {
        if (l && r) id = std::min(l->id, r->id);
        else if (l) id = l->id;
        else if (r) id = r->id;
    }
};

// 优先队列比较器（频率小的优先）
struct CompareNode {
    bool operator()(HuffmanNode* a, HuffmanNode* b) const {
        if (a->freq != b->freq) return a->freq > b->freq;
        return a->id > b->id; // tie-breaker: smaller id has higher priority
    }
};

// 递归释放哈夫曼树内存
void freeHuffmanTree(HuffmanNode* root) {
    if (!root) return;
    freeHuffmanTree(root->left);
    freeHuffmanTree(root->right);
    delete root;
}

// 生成哈夫曼编码（递归遍历树）
void generateHuffmanCodes(HuffmanNode* root, const string& code, unordered_map<unsigned char, string>& codeMap) {
    if (!root) return;
    // 叶子节点：记录编码
    if (!root->left && !root->right) {
        // 单字符情况：保证编码非空
        if (code.empty()) codeMap[root->ch] = "0";
        else codeMap[root->ch] = code;
        return;
    }
    if (root->left) generateHuffmanCodes(root->left, code + "0", codeMap);
    if (root->right) generateHuffmanCodes(root->right, code + "1", codeMap);
}

// 统计文件字符频率
unordered_map<unsigned char, uint32_t> countCharFrequency(const string& inputFile) {
    unordered_map<unsigned char, uint32_t> freqMap;
    ifstream inFile(inputFile, ios::binary);
    if (!inFile.is_open()) {
        cerr << "错误：无法打开文件 " << inputFile << endl;
        exit(1);
    }

    unsigned char ch;
    while (inFile.read(reinterpret_cast<char*>(&ch), 1)) {
        freqMap[ch]++;
    }
    inFile.close();
    return freqMap;
}

// 构建哈夫曼树并生成编码表
unordered_map<unsigned char, string> buildHuffmanTreeAndCodes(const unordered_map<unsigned char, uint32_t>& freqMap, HuffmanNode*& root) {
    priority_queue<HuffmanNode*, vector<HuffmanNode*>, CompareNode> pq;

    // 为保证稳定性，按字符顺序建立叶子并分配 id
    vector<pair<unsigned char, uint32_t>> entries;
    entries.reserve(freqMap.size());
    for (auto& p : freqMap) entries.emplace_back(p.first, p.second);
    sort(entries.begin(), entries.end(), [](const pair<unsigned char,uint32_t>& a, const pair<unsigned char,uint32_t>& b){
        return a.first < b.first;
    });

    int nextId = 0;
    for (auto& pair : entries) {
        pq.push(new HuffmanNode(pair.first, pair.second, nextId++));
    }

    if (pq.empty()) {
        root = nullptr;
    }
    else if (pq.size() == 1) {
        HuffmanNode* single = pq.top(); pq.pop();
        root = new HuffmanNode(single->freq, single, nullptr);
    }
    else {
        while (pq.size() > 1) {
            HuffmanNode* left = pq.top(); pq.pop();
            HuffmanNode* right = pq.top(); pq.pop();
            HuffmanNode* parent = new HuffmanNode(left->freq + right->freq, left, right);
            pq.push(parent);
        }
        root = pq.top();
    }

    unordered_map<unsigned char, string> codeMap;
    if (root) generateHuffmanCodes(root, "", codeMap);
    return codeMap;
}

// 压缩文件
void compressFile(const string& inputFile, const string& outputFile) {
    // 1. 统计字符频率
    auto freqMap = countCharFrequency(inputFile);
    if (freqMap.empty()) {
        cerr << "错误：源文件为空" << endl;
        return;
    }

    // 2. 构建哈夫曼树和编码表
    HuffmanNode* root = nullptr;
    auto codeMap = buildHuffmanTreeAndCodes(freqMap, root);

    // 3. 读取源文件，生成编码串
    ifstream inFile(inputFile, ios::binary);
    ofstream outFile(outputFile, ios::binary);
    if (!inFile.is_open() || !outFile.is_open()) {
        cerr << "错误：文件打开失败" << endl;
        freeHuffmanTree(root);
        exit(1);
    }

    // 写入编码表（用于解压）：先写字符数，再写每个字符+频率（uint32_t 固定宽度）
    uint32_t charCount = static_cast<uint32_t>(freqMap.size());
    outFile.write(reinterpret_cast<const char*>(&charCount), sizeof(charCount));
    // 按字符排序写入，保证序列化稳定
    vector<pair<unsigned char, uint32_t>> entries;
    entries.reserve(freqMap.size());
    for (auto& p : freqMap) entries.emplace_back(p.first, p.second);
    sort(entries.begin(), entries.end(), [](const pair<unsigned char,uint32_t>& a, const pair<unsigned char,uint32_t>& b){
        return a.first < b.first;
    });
    for (auto& pair : entries) {
        outFile.write(reinterpret_cast<const char*>(&pair.first), 1);
        outFile.write(reinterpret_cast<const char*>(&pair.second), sizeof(uint32_t));
    }

    // 写入编码后的二进制数据（按位流式写入，避免占用大量内存）
    // 先写一个 padding 占位字节，随后写数据，最后回填 padding
    std::streampos paddingPos = outFile.tellp();
    uint8_t paddingPlaceholder = 0;
    outFile.write(reinterpret_cast<const char*>(&paddingPlaceholder), sizeof(paddingPlaceholder));

    unsigned char outByte = 0;
    int bitsInCurrent = 0; // 已填入当前字节的位数（0..7）
    unsigned char ch;
    // 从文件开始读取并按 codeMap 写入位
    inFile.clear();
    inFile.seekg(0, ios::beg);
    while (inFile.read(reinterpret_cast<char*>(&ch), 1)) {
        const string& code = codeMap[ch];
        for (char cb : code) {
            if (cb == '1') outByte |= (1u << (7 - bitsInCurrent));
            bitsInCurrent++;
            if (bitsInCurrent == 8) {
                outFile.write(reinterpret_cast<const char*>(&outByte), 1);
                outByte = 0;
                bitsInCurrent = 0;
            }
        }
    }
    // 写入最后不足 8 位的字节（用 0 补齐）
    if (bitsInCurrent > 0) {
        outFile.write(reinterpret_cast<const char*>(&outByte), 1);
    }

    // 计算 padding 并回写到占位处（0 表示无补位）
    uint8_t padding = (bitsInCurrent == 0) ? 0 : static_cast<uint8_t>(8 - bitsInCurrent);
    outFile.seekp(paddingPos);
    outFile.write(reinterpret_cast<const char*>(&padding), sizeof(padding));
    outFile.close();
    freeHuffmanTree(root);

    // 计算压缩率
    ifstream in(inputFile, ios::binary | ios::ate);
    ifstream out(outputFile, ios::binary | ios::ate);
    long long originalSize = in.tellg();
    long long compressedSize = out.tellg();
    double ratio = (originalSize - compressedSize) * 100.0 / originalSize;
    cout << "压缩完成！" << endl;
    cout << "原文件大小：" << originalSize << " 字节" << endl;
    cout << "压缩后大小：" << compressedSize << " 字节" << endl;
    cout << "压缩率：" << ratio << "%" << endl;
}

// 从压缩文件中读取编码表，重建哈夫曼树
HuffmanNode* rebuildHuffmanTree(ifstream& inFile) {
    uint32_t charCount;
    inFile.read(reinterpret_cast<char*>(&charCount), sizeof(charCount));

    vector<pair<unsigned char, uint32_t>> entries;
    entries.reserve(charCount);
    for (uint32_t i = 0; i < charCount; i++) {
        unsigned char ch;
        uint32_t freq;
        inFile.read(reinterpret_cast<char*>(&ch), 1);
        inFile.read(reinterpret_cast<char*>(&freq), sizeof(uint32_t));
        entries.emplace_back(ch, freq);
    }

    // 为确保与压缩端一致，按字符排序并分配 id
    sort(entries.begin(), entries.end(), [](const pair<unsigned char,uint32_t>& a, const pair<unsigned char,uint32_t>& b){
        return a.first < b.first;
    });

    priority_queue<HuffmanNode*, vector<HuffmanNode*>, CompareNode> pq;
    int nextId = 0;
    for (auto& e : entries) {
        pq.push(new HuffmanNode(e.first, e.second, nextId++));
    }

    if (pq.empty()) return nullptr;
    if (pq.size() == 1) {
        HuffmanNode* single = pq.top(); pq.pop();
        return new HuffmanNode(single->freq, single, nullptr);
    }
    while (pq.size() > 1) {
        HuffmanNode* left = pq.top(); pq.pop();
        HuffmanNode* right = pq.top(); pq.pop();
        HuffmanNode* parent = new HuffmanNode(left->freq + right->freq, left, right);
        pq.push(parent);
    }
    return pq.top();
}

// 解压文件
void decompressFile(const string& inputFile, const string& outputFile) {
    ifstream inFile(inputFile, ios::binary);
    ofstream outFile(outputFile, ios::binary);
    if (!inFile.is_open() || !outFile.is_open()) {
        cerr << "错误：文件打开失败" << endl;
        exit(1);
    }

    // 1. 重建哈夫曼树
    HuffmanNode* root = rebuildHuffmanTree(inFile);
    if (!root) {
        cerr << "错误：哈夫曼树重建失败" << endl;
        return;
    }

    // 2. 读取 1 字节 padding
    uint8_t padding = 0;
    inFile.read(reinterpret_cast<char*>(&padding), sizeof(padding));

    // 3. 逐字节读取编码数据并按位解码（最后一个字节要去掉 padding 位）
    HuffmanNode* current = root;
    unsigned char byte;

    // 读取剩余所有字节到缓冲
    vector<unsigned char> bytes;
    while (inFile.read(reinterpret_cast<char*>(&byte), 1)) {
        bytes.push_back(byte);
    }
    if (!bytes.empty()) {
        size_t last = bytes.size() - 1;
        for (size_t idx = 0; idx < bytes.size(); ++idx) {
            unsigned char b = bytes[idx];
            int bits = 8;
            if (idx == last && padding > 0) bits = 8 - padding;
            for (int i = 7; i >= 8 - bits; --i) {
                bool bit = ((b >> i) & 1);
                if (!bit) current = current->left;
                else current = current->right;
                if (!current->left && !current->right) {
                    outFile.write(reinterpret_cast<const char*>(&current->ch), 1);
                    current = root;
                }
            }
        }
    }

    inFile.close();
    outFile.close();
    freeHuffmanTree(root);

    cout << "解压完成！" << endl;
}

// 验证解压文件与原文件是否一致
static bool verifyFiles(const string& originalFile, const string& restoredFile) {
    ifstream orig(originalFile, ios::binary);
    ifstream rest(restoredFile, ios::binary);
    if (!orig.is_open() || !rest.is_open()) {
        cerr << "错误：验证文件打开失败" << endl;
        return false;
    }

    // 比较文件大小
    orig.seekg(0, ios::end);
    rest.seekg(0, ios::end);
    auto origSize = orig.tellg();
    auto restSize = rest.tellg();
    if (origSize != restSize) {
        orig.close();
        rest.close();
        return false;
    }
    // 空文件视为一致
    if (origSize == 0) {
        orig.close();
        rest.close();
        return true;
    }

    // 逐块比较内容
    orig.seekg(0, ios::beg);
    rest.seekg(0, ios::beg);
    const size_t BUF_SIZE = 64 * 1024;
    vector<char> buf1(BUF_SIZE);
    vector<char> buf2(BUF_SIZE);

    streamoff remaining = origSize;
    while (remaining > 0) {
        size_t toRead = static_cast<size_t>(std::min<streamoff>(BUF_SIZE, remaining));
        orig.read(buf1.data(), toRead);
        rest.read(buf2.data(), toRead);
        streamsize r1 = orig.gcount();
        streamsize r2 = rest.gcount();
        if (r1 != r2) {
            orig.close();
            rest.close();
            return false;
        }
        if (r1 > 0 && std::memcmp(buf1.data(), buf2.data(), static_cast<size_t>(r1)) != 0) {
            orig.close();
            rest.close();
            return false;
        }
        remaining -= r1;
    }

    orig.close();
    rest.close();
    return true;
}

int main() {
    int choice;
    string inputPath, outputPath, restorePath;
    while (1) {
        cout << "===== 哈夫曼文件压缩/解压程序 =====" << endl;
        cout << "1. 按1压缩文件" << endl;
        cout << "2. 按2解压文件" << endl;
        cout << "3. 按0退出" << endl;
        cout << "4. 按3验证解压文件与源文件一致性" << endl;
        cout << "请输入操作选项：";
        cin >> choice;

        if (choice == 1) {
            cout << "请输入源文件路径：";
            cin >> inputPath;
            cout << "请输入压缩文件保存路径（建议后缀.huf）：";
            cin >> outputPath;
            compressFile(inputPath, outputPath);
            cout << endl;
        }
        else if (choice == 2) {
            cout << "请输入压缩文件路径：";
            cin >> inputPath;
            cout << "请输入解压文件保存路径：";
            cin >> outputPath;
            decompressFile(inputPath, outputPath);

            cout << "是否验证解压文件与原文件一致性？（输入原文件路径，否则输入n）：";
            cin >> restorePath;
            if (restorePath != "n") {
                if (verifyFiles(restorePath, outputPath)) {
                    cout << "验证成功：解压文件与原文件完全一致" << endl;
                }
                else {
                    cout << "验证失败：解压文件与原文件不一致" << endl;
                }
            }
            cout << endl;
        }
        else if (choice == 0 ){
			return 0;
        }
        else if(choice == 3) {
            cout << "请输入原文件路径：";
            cin >> inputPath;
            cout << "请输入解压文件路径：";
            cin >> outputPath;
            if (verifyFiles(inputPath, outputPath)) {
                cout << "验证成功：解压文件与原文件完全一致" << endl << endl;
            }
            else {
                cout << "验证失败：解压文件与原文件不一致" << endl << endl;
            }
		}
        else{
            cout << "无效选项！" << endl;
            cout << endl;
        }
    }

    return 0;
}




