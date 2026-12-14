#include "ftpclient.h"
#include <iostream>
#include <fstream>
#include <cstdio>
#include <sstream>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <chrono>
#include <iomanip>

typedef std::chrono::steady_clock Clock;
static const double PROGRESS_INTERVAL = 0.5;   // giay giua 2 lan cap nhat dong tien do

static double secondsSince(Clock::time_point t0)
{
    return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count() / 1e6;
}

// "12.50 MB" hoac "820.00 KB" (1 KB = 1024 byte, 1 MB = 1024 KB)
static string formatSize(double bytes)
{
    ostringstream os;
    os << fixed << setprecision(2);
    if (bytes >= 1024.0 * 1024.0) os << bytes / (1024.0 * 1024.0) << " MB";
    else                          os << bytes / 1024.0 << " KB";
    return os.str();
}

static string formatSpeed(double bytes, double seconds)
{
    if (seconds <= 0) seconds = 1e-6;                // tranh chia cho 0
    return formatSize(bytes / seconds) + "/s";
}

// Dong tien do ghi de len chinh no bang '\r'; fileSize < 0 nghia la khong biet kich thuoc
static void printProgress(const char* action, unsigned long done, long long fileSize, const string& speed)
{
    cout << '\r' << action << ": " << formatSize((double)done);
    if (fileSize > 0)
        cout << " / " << formatSize((double)fileSize) << " (" << (int)(done * 100.0 / fileSize) << "%)";
    cout << ", toc do " << speed << "        " << flush;
}

static void printSummary(const char* action, unsigned long total, double seconds)
{
    cout << action << " " << total << " byte trong " << fixed << setprecision(3) << seconds
         << " giay, toc do trung binh " << formatSpeed((double)total, seconds) << "." << endl;
    cout.unsetf(ios::fixed);
    cout << setprecision(6);
}

bool FtpDataClient::sendChecked(const char* buffer, unsigned int bufLen)
{
    try
    {
        localsocket.send(buffer, bufLen);
        return true;
    }
    catch (SocketException& e)
    {
        cerr << e.what() << endl;
        return false;
    }
}

FtpClient::FtpClient()
{
    loggedIn = false;
}


int FtpClient::readReplyRaw(string& text)
{
    char buf[1024];
    text.clear();

    int n = recvGetLine(buf, sizeof(buf) - 1);
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    text = buf;

    if (n < 4 || !isdigit((unsigned char)buf[0]) || !isdigit((unsigned char)buf[1]) || !isdigit((unsigned char)buf[2]))
        return -1;

    int code = atoi(string(buf, 3).c_str());

    if (buf[3] == '-')                      
    {
        string prefix(buf, 3);
        while (true)
        {
            n = recvGetLine(buf, sizeof(buf) - 1);
            if (n <= 0)
                return -1;
            buf[n] = '\0';
            text += buf;
            if (n >= 4 && strncmp(buf, prefix.c_str(), 3) == 0 && buf[3] == ' ')
                break;                      
        }
    }
    return code;
}
void FtpClient::closeAll()
{
    dataClient.close();
    TcpClient::close();
    loggedIn = false;
}

bool FtpClient::requireLogin()
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }
    return true;
}


bool FtpClient::prepareTransfer()
{
    if (!openPassiveChannel())
        return false;
    string reply;
    int code = sendCommand("TYPE I", reply);
    if (code != 200)
    {
        dataClient.close();
        return false;
    }
    return true;
}

void FtpClient::printReply(const string& text)
{
    string t = text;
    while (!t.empty() && (t[t.size() - 1] == '\n' || t[t.size() - 1] == '\r'))
        t.erase(t.size() - 1);
    if (!t.empty())
        cout << t << endl;
}


int FtpClient::readReply(string& text)
{
    int code = readReplyRaw(text);
    printReply(text);
    return code;
}


static string baseName(const string& path)
{
    size_t pos = path.find_last_of("/\\");
    return (pos == string::npos) ? path : path.substr(pos + 1);
}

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


bool FtpClient::open(const string& host, unsigned short port)
{
    loggedIn = false;
    if (!TcpClient::open(host, port))
    {
        TcpClient::close();               
        return false;
    }
    serverHost = host;

    string reply;
    int code = readReply(reply);          
    if (code != 220)
    {
        TcpClient::close();
        return false;
    }
    return true;
}
int FtpClient::sendUser(const string& user)
{
    if (!isConnected())
    {
        cout << "Chua ket noi toi Server" << endl;
        return -1;
    }
    string reply;
    int code = sendCommand("USER " + user, reply);
    if (code == 230)
        loggedIn = true;
    return code;
}
bool FtpClient::sendPass(const string& pass)
{
    if (!isConnected())
    {
        cout << "Chua ket noi toi Server" << endl;
        return false;
    }
    string reply;
    int code = sendCommand("PASS " + pass, reply);
    if (code == 230)
    {
        loggedIn = true;
        return true;
    }
    return false;
}


bool FtpClient::login(const string& user, const string& pass)
{
    int code = sendUser(user);
    if (code == 230)
        return true;
    if (code != 331)
        return false;
    return sendPass(pass);
}


bool FtpClient::quit()
{
    if (!isConnected())
        return false;
    string reply;
    int code = sendCommand("QUIT", reply);
    closeAll();
    return code == 221;
}


bool FtpClient::openPassiveChannel()
{
    string reply;
    int code = sendCommand("PASV", reply);
    if (code != 227)
    {
        return false;
    }
    size_t l = reply.find('(');
    size_t r = reply.find(')');
    if (l == string::npos || r == string::npos || r < l)
        return false;

    int v[6];
    int n = 0;
    stringstream ss(reply.substr(l + 1, r - l - 1));
    string luu;
    while (n < 6 && getline(ss, luu, ','))
        v[n++] = atoi(luu.c_str());
    if (n != 6)
        return false;

    unsigned short port = (unsigned short)(v[4] * 256 + v[5]);
    dataClient.close();                       
    return dataClient.open(serverHost, port);
}



bool FtpClient::pwd(string& path)
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }

    string reply;
    int code = sendCommand("PWD", reply);
    if (code != 257)
    {
        if (code >= 0) cout << reply;
        return false;
    }

    size_t l = reply.find('"');
    size_t r = reply.rfind('"');
    if (l != string::npos && r != string::npos && r > l)
        path = reply.substr(l + 1, r - l - 1);
    else
        path = reply;

    return true;
}


bool FtpClient::cd(const string& dir)
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }

    string reply;
    int code = sendCommand("CWD " + dir, reply);
    if (code != 250)
    {
        if (code >= 0) cout << reply;
        return false;
    }
    return true;
}

bool FtpClient::put(const string& localFile, const string& remoteDir)
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }

    ifstream in(localFile.c_str(), ios::binary);
    if (!in)
    {
        cout << "Khong mo duoc tep cuc bo: " << localFile << endl;
        return false;
    }

    in.seekg(0, ios::end);
    long long fileSize = (long long)in.tellg();
    in.seekg(0, ios::beg);

    size_t pos = localFile.find_last_of("/\\");
    string fileName = (pos == string::npos) ? localFile : localFile.substr(pos + 1);

    string remotePath;
    if (remoteDir.empty() || remoteDir == ".")
        remotePath = fileName;
    else if (remoteDir[remoteDir.size() - 1] == '/')
        remotePath = remoteDir + fileName;
    else
        remotePath = remoteDir + "/" + fileName;

    if (!openPassiveChannel())
    {
        in.close();
        return false;
    }

    string reply;
    int code = sendCommand("TYPE I", reply);
    if (code != 200)
    {
        if (code >= 0) cout << reply;
        dataClient.close();
        in.close();
        return false;
    }

    code = sendCommand("STOR " + remotePath, reply);
    if (code != 150 && code != 125)
    {
        if (code >= 0) cout << reply;
        dataClient.close();
        in.close();
        return false;
    }

    char buf[4096];
    unsigned long total = 0;
    Clock::time_point tStart = Clock::now();         // bat dau do tu khi nhan 150
    Clock::time_point tLast = tStart;
    unsigned long lastBytes = 0;
    bool shown = false;
    while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
    {
        streamsize n = in.gcount();
        if (n > 0)
        {
            // Kenh du lieu bi ngat giua chung: dung gui ngay, doc phan hoi (426) ben duoi
            if (!dataClient.sendChecked(buf, (unsigned int)n))
            {
                if (shown) cout << endl;
                shown = false;
                cout << "Kenh du lieu bi ngat sau " << total << " byte." << endl;
                break;
            }
            total += (unsigned long)n;

            double dt = secondsSince(tLast);
            if (dt >= PROGRESS_INTERVAL)             // toc do hien tai = byte trong 0.5 giay vua qua
            {
                printProgress("Dang gui", total, fileSize, formatSpeed((double)(total - lastBytes), dt));
                tLast = Clock::now();
                lastBytes = total;
                shown = true;
            }
        }
    }
    if (shown) cout << endl;

    in.close();
    dataClient.close();

    code = readReply(reply);
    if (code < 0)
    {
        TcpClient::close();
        loggedIn = false;
        cout << "Mat ket noi toi Server." << endl;
        return false;
    }

    if (code != 226 && code != 250)
    {
        cout << reply;
        return false;
    }

    printSummary("Da gui", total, secondsSince(tStart));   // ket thuc do khi nhan 226
    return true;
}


bool FtpClient::get(const string& remotePath, const string& localPath)
{
    if (!requireLogin())
        return false;
    string reply;

    if (!prepareTransfer())
        return false;
    int code;

    code = sendCommand("RETR " + remotePath, reply);
    if (code != 150 && code != 125)
    {
        dataClient.close();
        return false;
    }

    ofstream out(localPath.c_str(), ios::binary | ios::trunc);
    if (!out)
    {
        cout << "Khong mo duoc tep de ghi: " << localPath << endl;
        dataClient.close();
        readReply(reply);                 
        return false;
    }

    char buf[4096];
    int n;
    unsigned long total = 0;
    bool ok = true;
    Clock::time_point tStart = Clock::now();         // bat dau do tu khi nhan 150
    Clock::time_point tLast = tStart;
    unsigned long lastBytes = 0;
    bool shown = false;
    while ((n = dataClient.recvDataBuffer(buf, sizeof(buf))) > 0)
    {
        out.write(buf, n);
        if (!out)
        {
            ok = false;
            break;
        }
        total += (unsigned long)n;

        double dt = secondsSince(tLast);
        if (dt >= PROGRESS_INTERVAL)                 // khong biet kich thuoc tep (khong dung SIZE): chi hien so byte
        {
            printProgress("Dang nhan", total, -1, formatSpeed((double)(total - lastBytes), dt));
            tLast = Clock::now();
            lastBytes = total;
            shown = true;
        }
    }
    if (shown) cout << endl;
    if (n < 0)
        ok = false;
    out.close();
    dataClient.close();

    code = readReply(reply);
    if (code < 0)
    {
        closeAll();                      
        cout << "Mat ket noi toi Server." << endl;
    }
    if (!ok || (code != 226 && code != 250))
    {
        remove(localPath.c_str());        
        return false;
    }

    printSummary("Da nhan", total, secondsSince(tStart));  // ket thuc do khi nhan 226
    return true;
}


bool FtpClient::rename(const string& oldName, const string& newName)
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }

    string reply;
    int code = sendCommand("RNFR " + oldName, reply);
    if (code != 350)
    {
        if (code >= 0) cout << reply;
        return false;
    }

    code = sendCommand("RNTO " + newName, reply);
    if (code != 250)
    {
        if (code >= 0) cout << reply;
        return false;
    }

    return true;
}
