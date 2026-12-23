#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#endif
#include "ftpclient.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cctype>

static const int REPLY_TIMEOUT_SECONDS = 30;

// ============================================================
// Phan 1: Ham phu tro
// ============================================================

// Lay ten tep tu duong dan: "C:\\data\\a.txt" hoac "/data/a.txt" -> "a.txt"
static string baseName(const string& path)
{
    size_t pos = path.find_last_of("/\\");
    return (pos == string::npos) ? path : path.substr(pos + 1);
}

// Doi so byte sang chuoi de doc: "12.50 MB" hoac "820.00 KB" (1 KB = 1024 byte, 1 MB = 1024 KB)
static string formatSize(double bytes)
{
    ostringstream os;
    os << fixed << setprecision(2);
    if (bytes >= 1024.0 * 1024.0)
        os << bytes / (1024.0 * 1024.0) << " MB";
    else
        os << bytes / 1024.0 << " KB";
    return os.str();
}

// Thoi gian hien tai, don vi giay (chi ham nay dung thu vien chrono)
static double nowSeconds()
{
    return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();
}

// Dong tien do, ghi de len chinh no bang '\r' (fileSize < 0: khong biet kich thuoc, khong in %)
//   Dang gui: 3.66 MB / 5.00 MB (73%), toc do 3.42 MB/s
static void printProgress(const char* action, unsigned long done, long long fileSize, double speed)
{
    cout << '\r' << action << ": " << formatSize(done);
    if (fileSize > 0)
        cout << " / " << formatSize(fileSize) << " (" << (int)(done * 100.0 / fileSize) << "%)";
    cout << ", toc do " << formatSize(speed) << "/s        " << flush;
}

// Dong ket qua cuoi
//   Da gui 5242880 byte trong 3.250 giay, toc do trung binh 1.54 MB/s.
static void printResult(const char* action, unsigned long total, double seconds)
{
    if (seconds <= 0)
        seconds = 0.000001;                              // tranh chia cho 0
    ostringstream secondsText;
    secondsText << fixed << setprecision(3) << seconds;
    cout << action << " " << total << " byte trong " << secondsText.str()
         << " giay, toc do trung binh " << formatSize(total / seconds) << "/s." << endl;
}

// ============================================================
// Phan 2: Kenh du lieu
// ============================================================

class SocketTimeout : public TcpSocket
{
public:
    static void apply(TcpSocket& targetSocket, int seconds)
    {
        int socketDescriptor = targetSocket.*(&SocketTimeout::sockDesc);
#ifdef _WIN32
        DWORD timeout = seconds * 1000;
#else
        timeval timeout = { seconds, 0 };
#endif
        setsockopt(socketDescriptor, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
        setsockopt(socketDescriptor, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout));
    }
};

void FtpDataClient::setTimeout(int seconds)
{
    SocketTimeout::apply(localsocket, seconds);
}

bool FtpDataClient::sendChecked(const char* buffer, unsigned int bufLen)
{
    double sendStartTime = nowSeconds();
    try
    {
        localsocket.send(buffer, bufLen);
        bool sentBeforeTimeout = nowSeconds() - sendStartTime < REPLY_TIMEOUT_SECONDS - 1;
        return sentBeforeTimeout;
    }
    catch (SocketException& e)
    {
        cerr << e.what() << endl;
        return false;
    }
}

// ============================================================
// Phan 3: Gui lenh va doc phan hoi tren kenh dieu khien
// ============================================================

FtpClient::FtpClient()
{
    loggedIn = false;
}

// Doc 1 phan hoi cua Server va in ra man hinh. Tra ve ma 3 chu so, hoac -1 neu mat ket noi.
// Phan hoi nhieu dong (vd loi chao cua FileZilla):
//   220-FileZilla Server 0.9.60 beta      <- "ma-" : con dong tiep theo
//   220 Please visit ...                  <- "ma " : dong cuoi
int FtpClient::readReply(string& text)
{
    char line[1024];
    text.clear();

    int n = recvGetLine(line, sizeof(line) - 1);
    if (n <= 0)
        return -1;
    line[n] = '\0';
    text = line;
    if (n < 4 || !isdigit((unsigned char)line[0]) || !isdigit((unsigned char)line[1]) || !isdigit((unsigned char)line[2]))
        return -1;
    string code3(line, 3);

    if (line[3] == '-')                                  // phan hoi nhieu dong: doc den dong "ma "
    {
        while (true)
        {
            n = recvGetLine(line, sizeof(line) - 1);
            if (n <= 0)
                return -1;
            line[n] = '\0';
            text += line;
            if (n >= 4 && string(line, 3) == code3 && line[3] == ' ')
                break;
        }
    }

    // In ra man hinh (bo "\r\n" cuoi)
    string shown = text;
    while (!shown.empty() && (shown[shown.size() - 1] == '\n' || shown[shown.size() - 1] == '\r'))
        shown.erase(shown.size() - 1);
    cout << shown << endl;

    return atoi(code3.c_str());
}

// Gui 1 lenh FTP (them CRLF) va doc phan hoi. Phan hoi da duoc in trong readReply.
int FtpClient::sendCommand(const string& cmd, string& reply)
{
    sendStringRequest(cmd + "\r\n");
    int code = readReply(reply);
    if (code < 0)
    {
        closeAll();
        cout << "Mat ket noi toi Server." << endl;
    }
    return code;
}

void FtpClient::closeAll()
{
    dataClient.close();
    TcpClient::close();
    loggedIn = false;
}

// Mo kenh du lieu Passive (dung chung cho put va get), dung thu tu trong dac ta:
//   PASV -> 227 (h1,h2,h3,h4,p1,p2), ket noi toi cong p1*256+p2, roi TYPE I -> 200
bool FtpClient::openDataChannel()
{
    string reply;
    if (sendCommand("PASV", reply) != 227)
        return false;

    size_t l = reply.find('(');
    size_t r = reply.find(')');
    if (l == string::npos || r == string::npos || r < l)
        return false;

    int v[6];
    int n = 0;
    stringstream ss(reply.substr(l + 1, r - l - 1));
    string part;
    while (n < 6 && getline(ss, part, ','))
        v[n++] = atoi(part.c_str());
    if (n != 6)
        return false;

    // Ket noi toi host da open (khong dung h1..h4 cua Server)
    unsigned short port = (unsigned short)(v[4] * 256 + v[5]);
    dataClient.close();
    if (!dataClient.open(serverHost, port))
        return false;
    dataClient.setTimeout(REPLY_TIMEOUT_SECONDS);

    if (sendCommand("TYPE I", reply) != 200)
    {
        dataClient.close();
        return false;
    }
    return true;
}

// ============================================================
// Phan 4: Cac chuc nang C1 - C7
// ============================================================

// C1: Ket noi kenh dieu khien, doc loi chao 220
bool FtpClient::open(const string& host, unsigned short port)
{
    loggedIn = false;
    if (!TcpClient::open(host, port))
    {
        TcpClient::close();
        return false;
    }
    serverHost = host;
    SocketTimeout::apply(localsocket, REPLY_TIMEOUT_SECONDS);

    string reply;
    if (readReply(reply) != 220)
    {
        TcpClient::close();
        return false;
    }
    return true;
}

// C1: USER -> 331 (can mat khau) hoac 230 (dang nhap luon)
int FtpClient::sendUser(const string& user)
{
    string reply;
    int code = sendCommand("USER " + user, reply);
    if (code == 230)
        loggedIn = true;
    return code;
}

// C1: PASS -> 230 thanh cong, 530 sai tai khoan/mat khau
bool FtpClient::sendPass(const string& pass)
{
    string reply;
    if (sendCommand("PASS " + pass, reply) == 230)
        loggedIn = true;
    return loggedIn;
}

// C1: USER + PASS trong 1 lan goi
bool FtpClient::login(const string& user, const string& pass)
{
    int code = sendUser(user);
    if (code == 230)
        return true;
    if (code != 331)
        return false;
    return sendPass(pass);
}

// C2: PWD -> 257 "/duong/dan" is current directory.
bool FtpClient::pwd(string& path)
{
    string reply;
    if (sendCommand("PWD", reply) != 257)
        return false;

    // Lay phan nam trong cap dau ngoac kep
    size_t l = reply.find('"');
    size_t r = reply.rfind('"');
    if (l != string::npos && r != string::npos && r > l)
        path = reply.substr(l + 1, r - l - 1);
    else
        path = reply;
    return true;
}

// C3: CWD <thu muc> -> 250 thanh cong, 550 khong co thu muc
bool FtpClient::cd(const string& dir)
{
    string reply;
    return sendCommand("CWD " + dir, reply) == 250;
}

// C4: Upload. PASV, TYPE I, STOR -> 150, gui du lieu, dong kenh du lieu, -> 226
bool FtpClient::put(const string& localFile, const string& remoteDir)
{
    ifstream in(localFile.c_str(), ios::binary);
    if (!in)
    {
        cout << "Khong mo duoc tep cuc bo: " << localFile << endl;
        return false;
    }
    in.seekg(0, ios::end);
    long long fileSize = (long long)in.tellg();
    in.seekg(0, ios::beg);

    // Duong dan tren Server = <thu muc Server>/<ten tep>
    string remotePath = baseName(localFile);
    if (!remoteDir.empty() && remoteDir != ".")
    {
        if (remoteDir[remoteDir.size() - 1] == '/')
            remotePath = remoteDir + remotePath;
        else
            remotePath = remoteDir + "/" + remotePath;
    }

    if (!openDataChannel())
        return false;

    string reply;
    int code = sendCommand("STOR " + remotePath, reply);
    if (code != 150 && code != 125)
    {
        dataClient.close();
        return false;
    }

    // Gui tep theo tung khoi 4 KB
    char buf[4096];
    unsigned long total = 0;
    double startTime = nowSeconds();                     // bat dau do khi nhan 150
    double lastTime  = startTime;                        // lan in tien do gan nhat
    unsigned long lastBytes = 0;                         // so byte tai lan in do
    bool progressShown = false;
    bool allDataSent = true;

    while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
    {
        unsigned int n = (unsigned int)in.gcount();
        if (!dataClient.sendChecked(buf, n))             // kenh bi ngat: dung gui, Server se tra 426
        {
            if (progressShown) cout << endl;
            progressShown = false;
            cout << "Kenh du lieu bi ngat sau " << total << " byte." << endl;
            allDataSent = false;
            break;
        }
        total += n;

        // Cu 0.5 giay in 1 lan; toc do = so byte trong 0.5 giay vua qua / thoi gian do
        double now = nowSeconds();
        if (now - lastTime >= 0.5)
        {
            double speed = (total - lastBytes) / (now - lastTime);
            printProgress("Dang gui", total, fileSize, speed);
            lastTime = now;
            lastBytes = total;
            progressShown = true;
        }
    }
    if (progressShown) cout << endl;                     // xuong dong sau dong tien do
    in.close();
    dataClient.close();                                  // dong kenh du lieu = bao het tep

    code = readReply(reply);
    if (code < 0)
    {
        closeAll();
        cout << "Mat ket noi toi Server." << endl;
        return false;
    }
    if (!allDataSent || (code != 226 && code != 250))
        return false;

    printResult("Da gui", total, nowSeconds() - startTime);   // sau khi nhan 226
    return true;
}

// C5: Download. PASV, TYPE I, RETR -> 150, nhan du lieu den khi Server dong kenh, -> 226
// Loi giua chung thi xoa tep do dang.
bool FtpClient::get(const string& remotePath, const string& localPath)
{
    if (!openDataChannel())
        return false;

    string reply;
    int code = sendCommand("RETR " + remotePath, reply);
    if (code != 150 && code != 125)                      // vd 550: khong co tep
    {
        dataClient.close();
        return false;
    }

    // Mo tep cuc bo sau khi Server dong y, de khong xoa trang tep cu khi Server bao loi
    ofstream out(localPath.c_str(), ios::binary | ios::trunc);
    if (!out)
    {
        cout << "Khong mo duoc tep de ghi: " << localPath << endl;
        dataClient.close();
        readReply(reply);
        return false;
    }

    // Nhan tep theo tung khoi 4 KB (khong biet kich thuoc nen chi hien so byte)
    char buf[4096];
    unsigned long total = 0;
    bool ok = true;
    int n;
    double startTime = nowSeconds();                     // bat dau do khi nhan 150
    double lastTime  = startTime;                        // lan in tien do gan nhat
    unsigned long lastBytes = 0;                         // so byte tai lan in do
    bool progressShown = false;

    while ((n = dataClient.recvDataBuffer(buf, sizeof(buf))) > 0)
    {
        out.write(buf, n);
        if (!out)                                        // loi ghi dia
        {
            ok = false;
            break;
        }
        total += n;

        // Cu 0.5 giay in 1 lan; toc do = so byte trong 0.5 giay vua qua / thoi gian do
        double now = nowSeconds();
        if (now - lastTime >= 0.5)
        {
            double speed = (total - lastBytes) / (now - lastTime);
            printProgress("Dang nhan", total, -1, speed);
            lastTime = now;
            lastBytes = total;
            progressShown = true;
        }
    }
    if (n < 0)                                           // loi nhan du lieu
        ok = false;
    if (progressShown) cout << endl;                     // xuong dong sau dong tien do
    out.close();
    dataClient.close();

    code = readReply(reply);
    if (code < 0)
    {
        closeAll();
        cout << "Mat ket noi toi Server." << endl;
    }
    if (!ok || (code != 226 && code != 250))           // vd 426: kenh bi ngat giua chung
    {
        remove(localPath.c_str());                       // khong giu tep do dang
        return false;
    }

    printResult("Da nhan", total, nowSeconds() - startTime);  // sau khi nhan 226
    return true;
}

bool FtpClient::list(const string& remoteDir)
{
    if (!openDataChannel())
        return false;

    string listCommand = remoteDir.empty() ? "LIST" : "LIST " + remoteDir;
    string reply;
    int code = sendCommand(listCommand, reply);
    if (code != 150 && code != 125)
    {
        dataClient.close();
        return false;
    }

    char buf[4096];
    int bytesReceived;
    while ((bytesReceived = dataClient.recvDataBuffer(buf, sizeof(buf))) > 0)
        cout.write(buf, bytesReceived);
    cout << flush;
    dataClient.close();

    code = readReply(reply);
    if (code < 0)
    {
        closeAll();
        cout << "Mat ket noi toi Server." << endl;
        return false;
    }
    return bytesReceived == 0 && (code == 226 || code == 250);
}

// C6: RNFR <ten cu> -> 350, roi RNTO <ten moi> -> 250
bool FtpClient::rename(const string& oldName, const string& newName)
{
    string reply;
    if (sendCommand("RNFR " + oldName, reply) != 350)
        return false;
    return sendCommand("RNTO " + newName, reply) == 250;
}

// C7: QUIT -> 221, roi dong ket noi (dong ca khi Server khong tra 221)
bool FtpClient::quit()
{
    if (!isConnected())
        return false;
    string reply;
    int code = sendCommand("QUIT", reply);
    closeAll();
    return code == 221;
}
