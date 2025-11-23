#ifndef LIST_H
#define LIST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

// User node structure
struct node {
   char username[30];
   int socket;
   struct node *next;
};

// Room structure
struct room {
   char roomname[30];
   struct node *users;  // linked list of users in this room
   struct room *next;
};

// Direct connection structure
struct connection {
   int user1_socket;
   int user2_socket;
   char user1_name[30];
   char user2_name[30];
   struct connection *next;
};

/////////////////// USERLIST //////////////////////////

// User list functions
struct node* insertFirstU(struct node *head, int socket, char *username);
struct node* findU(struct node *head, char* username);
struct node* findUserBySocket(struct node *head, int socket);
struct node* deleteUser(struct node *head, int socket);
struct node* updateUsername(struct node *head, int socket, char *newname);

/////////////////// ROOMLIST //////////////////////////

// Room list functions
struct room* createRoom(struct room *head, char *roomname);
struct room* findRoom(struct room *head, char *roomname);
struct room* addUserToRoom(struct room *roomHead, char *roomname, int socket, char *username);
struct room* removeUserFromRoom(struct room *roomHead, char *roomname, int socket);
struct room* removeUserFromAllRooms(struct room *roomHead, int socket);
void listRooms(struct room *head, char *buffer);
void listUsersInRoom(struct room *roomHead, char *roomname, char *buffer);

/////////////////// CONNECTIONS ///////////////////////

// Direct connection functions
struct connection* addConnection(struct connection *head, int socket1, int socket2, char *user1, char *user2);
struct connection* removeConnection(struct connection *head, int socket1, int socket2);
struct connection* removeAllUserConnections(struct connection *head, int socket);
bool areConnected(struct connection *head, int socket1, int socket2);
void getConnectedUsers(struct connection *head, int socket, int *connected, int *count);

/////////////////// UTILITY ///////////////////////////

void listAllUsers(struct node *head, char *buffer);
void broadcastToRoom(struct room *roomHead, char *roomname, char *message, int sender_socket);
void broadcastToConnections(struct connection *connHead, int sender_socket, char *message);

#endif