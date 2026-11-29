#include <iostream>
#include "ftpcli.h"
using namespace std;

int main()
{
    cout << "FTP Client - LTHTM" << endl;
    FtpClientCLI cli;
    cli.run();
    return 0;
}
