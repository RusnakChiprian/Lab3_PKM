#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <winsock2.h>
#include <windows.h>

#pragma comment(lib, "Ws2_32.lib")

using namespace std;

const int SERVER_PORT = 5000;
const int BUFFER_SIZE = 8192;
const int EXPECTED_FRAGMENT_COUNT = 26;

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

bool receiveSingleBlock(SOCKET serverSocket, const FileHeader& header, sockaddr_in& clientAddress, int clientAddressSize) {
    cout << endl;
    cout << "Receiving file as one UDP datagram..." << endl;

    vector<char> buffer(BUFFER_SIZE);

    int received = recvfrom(
        serverSocket,
        buffer.data(),
        BUFFER_SIZE,
        0,
        (sockaddr*)&clientAddress,
        &clientAddressSize
    );

    if (received == SOCKET_ERROR) {
        printError("recvfrom()");
        return false;
    }

    string outputFileName = "udp_received_single_" + string(header.fileName);

    ofstream outputFile(outputFileName, ios::binary);

    if (!outputFile) {
        cout << "[ERROR] Cannot create output file." << endl;
        return false;
    }

    outputFile.write(buffer.data(), received);
    outputFile.close();

    cout << "[OK] File received as one UDP datagram." << endl;
    cout << "Saved as: " << outputFileName << endl;
    cout << "Received bytes: " << received << endl;

    return true;
}

bool receiveFragments(SOCKET serverSocket, const FileHeader& header, sockaddr_in& clientAddress, int clientAddressSize) {
    cout << endl;
    cout << "Receiving file in UDP fragments..." << endl;
    cout << "Expected fragments: " << header.fragmentCount << endl;

    vector<vector<char>> fragments(header.fragmentCount);
    vector<bool> receivedFlags(header.fragmentCount, false);

    int receivedFragments = 0;
    unsigned long long totalReceived = 0;

    while (receivedFragments < header.fragmentCount) {
        vector<char> packet(BUFFER_SIZE);

        int received = recvfrom(
            serverSocket,
            packet.data(),
            BUFFER_SIZE,
            0,
            (sockaddr*)&clientAddress,
            &clientAddressSize
        );

        if (received == SOCKET_ERROR) {
            printError("recvfrom()");
            return false;
        }

        if (received < sizeof(FragmentHeader)) {
            cout << "[ERROR] Packet is too small." << endl;
            continue;
        }

        FragmentHeader fragmentHeader;
        memcpy(&fragmentHeader, packet.data(), sizeof(FragmentHeader));

        if (fragmentHeader.index < 0 || fragmentHeader.index >= header.fragmentCount) {
            cout << "[ERROR] Invalid fragment index." << endl;
            continue;
        }

        if (fragmentHeader.size < 0 || fragmentHeader.size > received - (int)sizeof(FragmentHeader)) {
            cout << "[ERROR] Invalid fragment size." << endl;
            continue;
        }

        if (!receivedFlags[fragmentHeader.index]) {
            fragments[fragmentHeader.index].resize(fragmentHeader.size);

            if (fragmentHeader.size > 0) {
                memcpy(
                    fragments[fragmentHeader.index].data(),
                    packet.data() + sizeof(FragmentHeader),
                    fragmentHeader.size
                );
            }

            receivedFlags[fragmentHeader.index] = true;
            receivedFragments++;
            totalReceived += fragmentHeader.size;

            cout << "[OK] Fragment " << fragmentHeader.index + 1 << "/"
                << header.fragmentCount << " received. Size: "
                << fragmentHeader.size << " bytes." << endl;
        }
    }

    string outputFileName = "udp_received_fragments_" + string(header.fileName);

    ofstream outputFile(outputFileName, ios::binary);

    if (!outputFile) {
        cout << "[ERROR] Cannot create output file." << endl;
        return false;
    }

    for (int i = 0; i < header.fragmentCount; i++) {
        if (!fragments[i].empty()) {
            outputFile.write(fragments[i].data(), fragments[i].size());
        }
    }

    outputFile.close();

    cout << endl;
    cout << "[OK] File restored from UDP fragments." << endl;
    cout << "Saved as: " << outputFileName << endl;
    cout << "Total received bytes: " << totalReceived << endl;

    cout << endl;
    cout << "Opening restored TXT file..." << endl;
    ShellExecuteA(NULL, "open", outputFileName.c_str(), NULL, NULL, SW_SHOWNORMAL);

    return true;
}

int main() {
    cout << "Laboratory work #3" << endl;
    cout << "UDP SERVER application" << endl;
    cout << "SOCK_DGRAM / recvfrom() / sendto()" << endl;
    cout << "Port: " << SERVER_PORT << endl << endl;

    WSADATA wsaData;

    int startupResult = WSAStartup(MAKEWORD(2, 2), &wsaData);

    if (startupResult != 0) {
        cout << "[ERROR] WSAStartup failed. Code: " << startupResult << endl;
        return 1;
    }

    cout << "[OK] WinSock initialized." << endl;

    SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (serverSocket == INVALID_SOCKET) {
        printError("socket()");
        WSACleanup();
        return 1;
    }

    cout << "[OK] UDP socket created." << endl;

    BOOL reuseAddress = TRUE;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, (char*)&reuseAddress, sizeof(reuseAddress));

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    serverAddress.sin_port = htons(SERVER_PORT);

    if (bind(serverSocket, (sockaddr*)&serverAddress, sizeof(serverAddress)) == SOCKET_ERROR) {
        printError("bind()");
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "[OK] Server socket bound to port " << SERVER_PORT << "." << endl;
    cout << "Waiting for broadcast request from client..." << endl << endl;

    sockaddr_in clientAddress;
    int clientAddressSize = sizeof(clientAddress);

    char requestBuffer[256];

    int requestSize = recvfrom(
        serverSocket,
        requestBuffer,
        sizeof(requestBuffer) - 1,
        0,
        (sockaddr*)&clientAddress,
        &clientAddressSize
    );

    if (requestSize == SOCKET_ERROR) {
        printError("recvfrom() broadcast request");
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    requestBuffer[requestSize] = '\0';

    cout << "[OK] Broadcast request received." << endl;
    cout << "Client IP: " << inet_ntoa(clientAddress.sin_addr) << endl;
    cout << "Client port: " << ntohs(clientAddress.sin_port) << endl;
    cout << "Request text: " << requestBuffer << endl << endl;

    const char* response = "UDP_SERVER_FOUND";

    int sent = sendto(
        serverSocket,
        response,
        (int)strlen(response),
        0,
        (sockaddr*)&clientAddress,
        clientAddressSize
    );

    if (sent == SOCKET_ERROR) {
        printError("sendto() server response");
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "[OK] Response sent to client." << endl;
    cout << "Now server will receive file data from this client." << endl << endl;

    for (int i = 0; i < 2; i++) {
        FileHeader header;

        int headerSize = recvfrom(
            serverSocket,
            (char*)&header,
            sizeof(header),
            0,
            (sockaddr*)&clientAddress,
            &clientAddressSize
        );

        if (headerSize == SOCKET_ERROR) {
            printError("recvfrom() file header");
            break;
        }

        if (headerSize != sizeof(header)) {
            cout << "[ERROR] Invalid file header size." << endl;
            break;
        }

        cout << "----------------------------------------" << endl;
        cout << "File header received." << endl;
        cout << "File name: " << header.fileName << endl;
        cout << "File size: " << header.fileSize << " bytes" << endl;
        cout << "Mode: " << header.mode << endl;
        cout << "Fragments: " << header.fragmentCount << endl;

        if (header.mode == 1) {
            receiveSingleBlock(serverSocket, header, clientAddress, clientAddressSize);
        }
        else if (header.mode == 2) {
            receiveFragments(serverSocket, header, clientAddress, clientAddressSize);
        }
        else {
            cout << "[ERROR] Unknown transfer mode." << endl;
        }
    }

    cout << endl;
    cout << "Closing UDP server socket..." << endl;

    closesocket(serverSocket);
    WSACleanup();

    cout << "[OK] UDP server finished successfully." << endl;

    return 0;
}