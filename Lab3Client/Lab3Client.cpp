#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <winsock2.h>
#include <windows.h>

#pragma comment(lib, "Ws2_32.lib")

using namespace std;

const char* BROADCAST_IP = "255.255.255.255";
const int SERVER_PORT = 5000;
const int FRAGMENT_COUNT = 26;
const int BUFFER_SIZE = 8192;
const char* TEST_FILE_NAME = "udp_test.txt";

struct FileHeader {
    int mode;               // 1 - one block, 2 - fragments
    int fragmentCount;
    unsigned long long fileSize;
    char fileName[260];
};

struct FragmentHeader {
    int index;
    int size;
};

void printError(const string& operation) {
    cout << "[ERROR] " << operation << " failed. Code: " << WSAGetLastError() << endl;
}

void createTestFileIfNotExists() {
    ifstream checkFile(TEST_FILE_NAME, ios::binary);

    if (checkFile.good()) {
        checkFile.close();
        cout << "[OK] Test file already exists: " << TEST_FILE_NAME << endl;
        return;
    }

    checkFile.close();

    ofstream testFile(TEST_FILE_NAME, ios::binary);

    testFile << "Laboratory work #3\n";
    testFile << "Programming computer networks\n";
    testFile << "UDP client-server file transfer using Windows Sockets.\n";
    testFile << "This file is transmitted using SOCK_DGRAM, sendto() and recvfrom().\n";
    testFile << "First it is sent as one UDP datagram.\n";
    testFile << "Then it is sent in 26 UDP fragments.\n";

    testFile.close();

    cout << "[OK] Test file created: " << TEST_FILE_NAME << endl;
}

bool readFile(const string& fileName, vector<char>& data) {
    ifstream file(fileName, ios::binary);

    if (!file) {
        cout << "[ERROR] Cannot open file: " << fileName << endl;
        return false;
    }

    file.seekg(0, ios::end);
    size_t fileSize = (size_t)file.tellg();
    file.seekg(0, ios::beg);

    data.resize(fileSize);

    if (fileSize > 0) {
        file.read(data.data(), fileSize);
    }

    file.close();

    return true;
}

FileHeader createHeader(int mode, int fragmentCount, unsigned long long fileSize, const string& fileName) {
    FileHeader header;
    header.mode = mode;
    header.fragmentCount = fragmentCount;
    header.fileSize = fileSize;

    memset(header.fileName, 0, sizeof(header.fileName));
    strcpy_s(header.fileName, fileName.c_str());

    return header;
}

bool sendFileAsSingleDatagram(SOCKET clientSocket, sockaddr_in& serverAddress, const string& fileName, const vector<char>& data) {
    cout << endl;
    cout << "Sending file as one UDP datagram..." << endl;

    FileHeader header = createHeader(1, 1, data.size(), fileName);

    int sentHeader = sendto(
        clientSocket,
        (char*)&header,
        sizeof(header),
        0,
        (sockaddr*)&serverAddress,
        sizeof(serverAddress)
    );

    if (sentHeader == SOCKET_ERROR) {
        printError("sendto() file header");
        return false;
    }

    Sleep(300);

    int sentData = sendto(
        clientSocket,
        data.data(),
        (int)data.size(),
        0,
        (sockaddr*)&serverAddress,
        sizeof(serverAddress)
    );

    if (sentData == SOCKET_ERROR) {
        printError("sendto() file data");
        return false;
    }

    cout << "[OK] File sent as one UDP datagram." << endl;
    cout << "Sent bytes: " << sentData << endl;

    return true;
}

bool sendFileInFragments(SOCKET clientSocket, sockaddr_in& serverAddress, const string& fileName, const vector<char>& data) {
    cout << endl;
    cout << "Sending file in UDP fragments..." << endl;
    cout << "Fragments count: " << FRAGMENT_COUNT << endl;

    FileHeader header = createHeader(2, FRAGMENT_COUNT, data.size(), fileName);

    int sentHeader = sendto(
        clientSocket,
        (char*)&header,
        sizeof(header),
        0,
        (sockaddr*)&serverAddress,
        sizeof(serverAddress)
    );

    if (sentHeader == SOCKET_ERROR) {
        printError("sendto() fragments header");
        return false;
    }

    Sleep(300);

    size_t fileSize = data.size();
    size_t baseFragmentSize = fileSize / FRAGMENT_COUNT;
    size_t remainder = fileSize % FRAGMENT_COUNT;
    size_t offset = 0;

    for (int i = 0; i < FRAGMENT_COUNT; i++) {
        size_t currentFragmentSize = baseFragmentSize;

        if (i < (int)remainder) {
            currentFragmentSize++;
        }

        FragmentHeader fragmentHeader;
        fragmentHeader.index = i;
        fragmentHeader.size = (int)currentFragmentSize;

        vector<char> packet(sizeof(FragmentHeader) + currentFragmentSize);

        memcpy(packet.data(), &fragmentHeader, sizeof(FragmentHeader));

        if (currentFragmentSize > 0) {
            memcpy(packet.data() + sizeof(FragmentHeader), data.data() + offset, currentFragmentSize);
        }

        int sent = sendto(
            clientSocket,
            packet.data(),
            (int)packet.size(),
            0,
            (sockaddr*)&serverAddress,
            sizeof(serverAddress)
        );

        if (sent == SOCKET_ERROR) {
            printError("sendto() fragment");
            return false;
        }

        offset += currentFragmentSize;

        cout << "[OK] Fragment " << i + 1 << "/" << FRAGMENT_COUNT
            << " sent. Size: " << currentFragmentSize << " bytes." << endl;

        Sleep(50);
    }

    cout << endl;
    cout << "[OK] File sent in UDP fragments." << endl;
    cout << "Total sent bytes: " << data.size() << endl;

    return true;
}

int main() {
    cout << "Laboratory work #3" << endl;
    cout << "UDP CLIENT application" << endl;
    cout << "SOCK_DGRAM / sendto() / recvfrom()" << endl;
    cout << "Broadcast IP: " << BROADCAST_IP << endl;
    cout << "Server port: " << SERVER_PORT << endl;
    cout << "Conditional variant: XX = " << FRAGMENT_COUNT << endl << endl;

    createTestFileIfNotExists();

    vector<char> fileData;

    if (!readFile(TEST_FILE_NAME, fileData)) {
        return 1;
    }

    cout << "[OK] File loaded." << endl;
    cout << "File name: " << TEST_FILE_NAME << endl;
    cout << "File size: " << fileData.size() << " bytes" << endl;

    if (fileData.size() > 60000) {
        cout << "[ERROR] File is too large for one UDP datagram in this demo." << endl;
        return 1;
    }

    WSADATA wsaData;

    int startupResult = WSAStartup(MAKEWORD(2, 2), &wsaData);

    if (startupResult != 0) {
        cout << "[ERROR] WSAStartup failed. Code: " << startupResult << endl;
        return 1;
    }

    cout << "[OK] WinSock initialized." << endl;

    SOCKET clientSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (clientSocket == INVALID_SOCKET) {
        printError("socket()");
        WSACleanup();
        return 1;
    }

    cout << "[OK] UDP socket created." << endl;

    BOOL broadcast = TRUE;

    if (setsockopt(clientSocket, SOL_SOCKET, SO_BROADCAST, (char*)&broadcast, sizeof(broadcast)) == SOCKET_ERROR) {
        printError("setsockopt(SO_BROADCAST)");
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "[OK] Broadcast mode enabled." << endl;

    DWORD timeout = 5000;
    setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));

    sockaddr_in broadcastAddress;
    broadcastAddress.sin_family = AF_INET;
    broadcastAddress.sin_addr.s_addr = inet_addr(BROADCAST_IP);
    broadcastAddress.sin_port = htons(SERVER_PORT);

    const char* request = "UDP_CLIENT_DISCOVERY_REQUEST";

    cout << endl;
    cout << "Sending broadcast request to find server..." << endl;

    int sentRequest = sendto(
        clientSocket,
        request,
        (int)strlen(request),
        0,
        (sockaddr*)&broadcastAddress,
        sizeof(broadcastAddress)
    );

    if (sentRequest == SOCKET_ERROR) {
        printError("sendto() broadcast request");
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "[OK] Broadcast request sent." << endl;
    cout << "Waiting for server response..." << endl;

    char responseBuffer[256];
    sockaddr_in serverAddress;
    int serverAddressSize = sizeof(serverAddress);

    int responseSize = recvfrom(
        clientSocket,
        responseBuffer,
        sizeof(responseBuffer) - 1,
        0,
        (sockaddr*)&serverAddress,
        &serverAddressSize
    );

    if (responseSize == SOCKET_ERROR) {
        printError("recvfrom() server response");
        cout << endl;
        cout << "Hint: Windows Firewall may block broadcast packets." << endl;
        cout << "Try allowing the program in firewall or run Visual Studio as administrator." << endl;

        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    responseBuffer[responseSize] = '\0';

    cout << "[OK] Server response received." << endl;
    cout << "Server IP: " << inet_ntoa(serverAddress.sin_addr) << endl;
    cout << "Server port: " << ntohs(serverAddress.sin_port) << endl;
    cout << "Response text: " << responseBuffer << endl;

    sendFileAsSingleDatagram(clientSocket, serverAddress, TEST_FILE_NAME, fileData);

    Sleep(1000);

    sendFileInFragments(clientSocket, serverAddress, TEST_FILE_NAME, fileData);

    cout << endl;
    cout << "Closing UDP client socket..." << endl;

    closesocket(clientSocket);
    WSACleanup();

    cout << "[OK] UDP client finished successfully." << endl;

    return 0;
}