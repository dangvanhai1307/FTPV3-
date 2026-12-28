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

static string baseName(const string& path)
{
    size_t pos = path.find_last_of("/\\");
    return (pos == string::npos) ? path : path.substr(pos + 1);
}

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

static double nowSeconds()
{
    return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();
}

static void printProgress(const char* action, unsigned long done, long long fileSize, double speed)
{
    cout << '\r' << action << ": " << formatSize(done);
    if (fileSize > 0)
        cout << " / " << formatSize(fileSize) << " (" << (int)(done * 100.0 / fileSize) << "%)";
    cout << ", toc do " << formatSize(speed) << "/s        " << flush;
}

static void printResult(const char* action, unsigned long total, double seconds)
{
    if (seconds <= 0)
        seconds = 0.000001;
    ostringstream secondsText;
    secondsText << fixed << setprecision(3) << seconds;
    cout << action << " " << total << " byte trong " << secondsText.str()
         << " giay, toc do trung binh " << formatSize(total / seconds) << "/s." << endl;
}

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

FtpClient::FtpClient()
{
    loggedIn = false;
}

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

    if (line[3] == '-')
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

    string shown = text;
    while (!shown.empty() && (shown[shown.size() - 1] == '\n' || shown[shown.size() - 1] == '\r'))
        shown.erase(shown.size() - 1);
    cout << shown << endl;

    return atoi(code3.c_str());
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

void FtpClient::closeAll()
{
    dataClient.close();
    TcpClient::close();
    loggedIn = false;
}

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

int FtpClient::sendUser(const string& user)
{
    string reply;
    int code = sendCommand("USER " + user, reply);
    if (code == 230)
        loggedIn = true;
    return code;
}

bool FtpClient::sendPass(const string& pass)
{
    string reply;
    if (sendCommand("PASS " + pass, reply) == 230)
        loggedIn = true;
    return loggedIn;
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

bool FtpClient::pwd(string& path)
{
    string reply;
    if (sendCommand("PWD", reply) != 257)
        return false;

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
    string reply;
    return sendCommand("CWD " + dir, reply) == 250;
}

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

    char buf[4096];
    unsigned long total = 0;
    double startTime = nowSeconds();
    double lastTime  = startTime;
    unsigned long lastBytes = 0;
    bool progressShown = false;
    bool allDataSent = true;

    while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
    {
        unsigned int n = (unsigned int)in.gcount();
        if (!dataClient.sendChecked(buf, n))
        {
            if (progressShown) cout << endl;
            progressShown = false;
            cout << "Kenh du lieu bi ngat sau " << total << " byte." << endl;
            allDataSent = false;
            break;
        }
        total += n;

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
    if (progressShown) cout << endl;
    in.close();
    dataClient.close();

    code = readReply(reply);
    if (code < 0)
    {
        closeAll();
        cout << "Mat ket noi toi Server." << endl;
        return false;
    }
    if (!allDataSent || (code != 226 && code != 250))
        return false;

    printResult("Da gui", total, nowSeconds() - startTime);
    return true;
}

bool FtpClient::get(const string& remotePath, const string& localPath)
{
    if (!openDataChannel())
        return false;

    string reply;
    int code = sendCommand("RETR " + remotePath, reply);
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
    unsigned long total = 0;
    bool ok = true;
    int n;
    double startTime = nowSeconds();
    double lastTime  = startTime;
    unsigned long lastBytes = 0;
    bool progressShown = false;

    while ((n = dataClient.recvDataBuffer(buf, sizeof(buf))) > 0)
    {
        out.write(buf, n);
        if (!out)
        {
            ok = false;
            break;
        }
        total += n;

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
    if (n < 0)
        ok = false;
    if (progressShown) cout << endl;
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

    printResult("Da nhan", total, nowSeconds() - startTime);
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

bool FtpClient::rename(const string& oldName, const string& newName)
{
    string reply;
    if (sendCommand("RNFR " + oldName, reply) != 350)
        return false;
    return sendCommand("RNTO " + newName, reply) == 250;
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
