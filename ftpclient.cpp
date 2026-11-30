#include "ftpclient.h"
#include <iostream>
#include <fstream>
#include <cstdio>
#include <sstream>
#include <cstdlib>
#include <cstring>
#include <cctype>

FtpClient::FtpClient()
{
    loggedIn = false;
}

/*
    Doc mot phan hoi cua Server tren kenh dieu khien.
    - recvGetLine tra so byte doc duoc, KHONG tu them '\0' -> tu them.
    - Phan hoi nhieu dong: cac dong dau co dang "xyz-...", dong cuoi "xyz <dau cach>...".
    Tra ve ma 3 chu so, hoac -1 neu loi / Server dong ket noi.
*/
int FtpClient::readReply(string& text)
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

    if (buf[3] == '-')                       // phan hoi nhieu dong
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
                break;                       // dong cuoi
        }
    }
    return code;
}

int FtpClient::sendCommand(const string& cmd, string& reply)
{
    sendStringRequest(cmd + "\r\n");
    int code = readReply(reply);
    if (code < 0)                       // Server dong ket noi hoac phan hoi sai dinh dang
    {
        dataClient.close();
        TcpClient::close();
        loggedIn = false;
        cout << "Mat ket noi toi Server." << endl;
    }
    return code;
}

// Mo ket noi dieu khien toi Server va nhan ban tin chao 220
bool FtpClient::open(const string& host, unsigned short port)
{
    loggedIn = false;
    if (!TcpClient::open(host, port))
        return false;
    serverHost = host;

    string reply;
    int code = readReply(reply);
    if (code != 220)
    {
        cout << reply;
        TcpClient::close();
        return false;
    }
    return true;
}

// USER roi PASS
bool FtpClient::login(const string& user, const string& pass)
{
    if (!isConnected())
    {
        cout << "Chua ket noi toi Server" << endl;
        return false;
    }
    string reply;
    int code = sendCommand("USER " + user, reply);
    if (code == 230)
    {
        loggedIn = true;
        return true;
    }
    if (code != 331)
    {
        cout << reply;
        return false;
    }
    code = sendCommand("PASS " + pass, reply);
    if (code == 230)
    {
        loggedIn = true;
        return true;
    }
    cout << reply;           // vi du 530 Login or password incorrect
    return false;
}

// QUIT roi dong ket noi dieu khien (va kenh du lieu neu con)
bool FtpClient::quit()
{
    if (!isConnected())
        return false;
    string reply;
    int code = sendCommand("QUIT", reply);
    dataClient.close();
    TcpClient::close();
    loggedIn = false;
    return code == 221;
}

/*
    Dung chung cho get va put:
    gui PASV, doc 227 "(h1,h2,h3,h4,p1,p2)", cong = p1*256 + p2,
    mo dataClient toi serverHost:cong (dung dia chi Server da ket noi, khong dung IP trong 227).
*/
bool FtpClient::openPassiveChannel()
{
    string reply;
    int code = sendCommand("PASV", reply);
    if (code != 227)
    {
        cout << reply;
        return false;
    }
    size_t l = reply.find('(');
    size_t r = reply.find(')');
    if (l == string::npos || r == string::npos || r < l)
        return false;

    int v[6];
    int n = 0;
    stringstream ss(reply.substr(l + 1, r - l - 1));
    string tok;
    while (n < 6 && getline(ss, tok, ','))
        v[n++] = atoi(tok.c_str());
    if (n != 6)
        return false;

    unsigned short port = (unsigned short)(v[4] * 256 + v[5]);
    dataClient.close();                       // dung lai cung doi tuong cho moi lan truyen
    return dataClient.open(serverHost, port);
}

// ---------------------------------------------------------------
// TODO: cac ham duoi day chua viet. Lam theo sequence tuong ung.
// ---------------------------------------------------------------

// C2 - xem seq_c2_pwd.mmd. Gui "PWD", doi ma 257, lay duong dan trong cap dau nhay kep.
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

// C3 - xem seq_c3_cd.mmd. Gui "CWD <dir>", doi ma 250 (550 neu khong ton tai).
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

// C4 - xem seq_c4_put.mmd. openPassiveChannel -> TYPE I (200) -> STOR (150)
//      -> doc tep, dataClient.sendDataBuffer -> dataClient.close() -> doc 226.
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
    while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
    {
        streamsize n = in.gcount();
        if (n > 0)
        {
            dataClient.sendDataBuffer(buf, (unsigned int)n);
            total += (unsigned long)n;
        }
    }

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

    cout << "Da gui " << total << " byte." << endl;
    return true;
}

// C5 - xem seq_c5_download.mmd
bool FtpClient::get(const string& remotePath, const string& localPath)
{
    if (!loggedIn)
    {
        cout << "Chua dang nhap." << endl;
        return false;
    }
    string reply;

    // 1. Mo kenh du lieu Passive (PASV -> 227 -> ket noi toi cong Server cap)
    if (!openPassiveChannel())
        return false;

    // 2. Chon kieu truyen nhi phan
    int code = sendCommand("TYPE I", reply);
    if (code != 200)
    {
        if (code >= 0) cout << reply;
        dataClient.close();
        return false;
    }

    // 3. Yeu cau tai tep. 550 = khong co tep / khong du quyen -> KHONG co 226 theo sau
    code = sendCommand("RETR " + remotePath, reply);
    if (code != 150 && code != 125)
    {
        if (code >= 0) cout << reply;
        dataClient.close();
        return false;
    }

    // 4. Mo tep dich (nhi phan). Mo sau khi Server dong y de khong tao tep rong khi bi 550
    ofstream out(localPath.c_str(), ios::binary | ios::trunc);
    if (!out)
    {
        cout << "Khong mo duoc tep de ghi: " << localPath << endl;
        dataClient.close();
        readReply(reply);                 // doc 426/451 de kenh dieu khien khong bi lech
        return false;
    }

    // 5. Nhan du lieu qua kenh du lieu cho den khi Server dong kenh (recv tra 0)
    char buf[4096];
    int n;
    unsigned long total = 0;
    bool ok = true;
    while ((n = dataClient.recvDataBuffer(buf, sizeof(buf))) > 0)
    {
        out.write(buf, n);
        if (!out)
        {
            ok = false;
            break;
        }
        total += (unsigned long)n;
    }
    if (n < 0)
        ok = false;
    out.close();
    dataClient.close();

    // 6. Doc phan hoi cuoi tren kenh dieu khien: 226 (hoac 250) = truyen xong
    code = readReply(reply);
    if (code < 0)
    {
        TcpClient::close();               // mat ket noi dieu khien
        loggedIn = false;
        cout << "Mat ket noi toi Server." << endl;
    }
    if (!ok || (code != 226 && code != 250))
    {
        remove(localPath.c_str());        // xoa tep do dang
        if (code >= 0 && code != 226 && code != 250)
            cout << reply;
        return false;
    }

    cout << "Da nhan " << total << " byte." << endl;
    return true;
}

// C6 - xem seq_c6_rename.mmd. "RNFR <oldName>" (350) roi "RNTO <newName>" (250).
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
