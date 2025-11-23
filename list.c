#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <sys/socket.h>
#include "list.h"

/////////////////// USERLIST FUNCTIONS //////////////////////////

// Insert user at the first location
struct node* insertFirstU(struct node *head, int socket, char *username) {
    if(findU(head, username) == NULL) {
        // Create a new node
        struct node *link = (struct node*) malloc(sizeof(struct node));
        link->socket = socket;
        strcpy(link->username, username);
        
        // Point it to old first node
        link->next = head;
        
        // Point first to new first node
        head = link;
    }
    else {
        printf("Duplicate username: %s\n", username);
    }
    return head;
}

// Find a user by username
struct node* findU(struct node *head, char* username) {
    struct node* current = head;
    
    if(head == NULL) {
        return NULL;
    }
    
    while(current != NULL) {
        if(strcmp(current->username, username) == 0) {
            return current;
        }
        current = current->next;
    }
    
    return NULL;
}

// Find a user by socket
struct node* findUserBySocket(struct node *head, int socket) {
    struct node* current = head;
    
    while(current != NULL) {
        if(current->socket == socket) {
            return current;
        }
        current = current->next;
    }
    
    return NULL;
}

// Delete a user from the list
struct node* deleteUser(struct node *head, int socket) {
    struct node *current = head;
    struct node *previous = NULL;
    
    // If list is empty
    if(head == NULL) {
        return NULL;
    }
    
    // Navigate through list
    while(current != NULL && current->socket != socket) {
        previous = current;
        current = current->next;
    }
    
    // If user was not found
    if(current == NULL) {
        return head;
    }
    
    // If it's the first node
    if(previous == NULL) {
        head = current->next;
    } else {
        previous->next = current->next;
    }
    
    free(current);
    return head;
}

// Update username for a socket
struct node* updateUsername(struct node *head, int socket, char *newname) {
    struct node* user = findUserBySocket(head, socket);
    if(user != NULL) {
        strcpy(user->username, newname);
    }
    return head;
}

// List all users
void listAllUsers(struct node *head, char *buffer) {
    struct node *current = head;
    strcpy(buffer, "\n===== All Users =====\n");
    
    if(current == NULL) {
        strcat(buffer, "No users connected.\n");
    }
    
    while(current != NULL) {
        char temp[100];
        sprintf(temp, "- %s (socket: %d)\n", current->username, current->socket);
        strcat(buffer, temp);
        current = current->next;
    }
}

/////////////////// ROOMLIST FUNCTIONS //////////////////////////

// Create a new room
struct room* createRoom(struct room *head, char *roomname) {
    // Check if room already exists
    if(findRoom(head, roomname) != NULL) {
        printf("Room %s already exists\n", roomname);
        return head;
    }
    
    // Create new room
    struct room *newRoom = (struct room*) malloc(sizeof(struct room));
    strcpy(newRoom->roomname, roomname);
    newRoom->users = NULL;
    newRoom->next = head;
    
    return newRoom;
}

// Find a room by name
struct room* findRoom(struct room *head, char *roomname) {
    struct room *current = head;
    
    while(current != NULL) {
        if(strcmp(current->roomname, roomname) == 0) {
            return current;
        }
        current = current->next;
    }
    
    return NULL;
}

// Add user to a room
struct room* addUserToRoom(struct room *roomHead, char *roomname, int socket, char *username) {
    struct room *room = findRoom(roomHead, roomname);
    
    if(room == NULL) {
        printf("Room %s does not exist\n", roomname);
        return roomHead;
    }
    
    // Check if user is already in room
    if(findUserBySocket(room->users, socket) != NULL) {
        printf("User already in room %s\n", roomname);
        return roomHead;
    }
    
    // Add user to room
    room->users = insertFirstU(room->users, socket, username);
    
    return roomHead;
}

// Remove user from a specific room
struct room* removeUserFromRoom(struct room *roomHead, char *roomname, int socket) {
    struct room *room = findRoom(roomHead, roomname);
    
    if(room == NULL) {
        return roomHead;
    }
    
    room->users = deleteUser(room->users, socket);
    
    return roomHead;
}

// Remove user from all rooms
struct room* removeUserFromAllRooms(struct room *roomHead, int socket) {
    struct room *current = roomHead;
    
    while(current != NULL) {
        current->users = deleteUser(current->users, socket);
        current = current->next;
    }
    
    return roomHead;
}

// List all rooms
void listRooms(struct room *head, char *buffer) {
    struct room *current = head;
    strcpy(buffer, "\n===== All Rooms =====\n");
    
    if(current == NULL) {
        strcat(buffer, "No rooms available.\n");
    }
    
    while(current != NULL) {
        char temp[100];
        int userCount = 0;
        struct node *user = current->users;
        while(user != NULL) {
            userCount++;
            user = user->next;
        }
        sprintf(temp, "- %s (%d users)\n", current->roomname, userCount);
        strcat(buffer, temp);
        current = current->next;
    }
}

// List users in a specific room
void listUsersInRoom(struct room *roomHead, char *roomname, char *buffer) {
    struct room *room = findRoom(roomHead, roomname);
    
    if(room == NULL) {
        strcpy(buffer, "Room not found.\n");
        return;
    }
    
    sprintf(buffer, "\n===== Users in %s =====\n", roomname);
    
    struct node *user = room->users;
    if(user == NULL) {
        strcat(buffer, "No users in this room.\n");
    }
    
    while(user != NULL) {
        char temp[100];
        sprintf(temp, "- %s\n", user->username);
        strcat(buffer, temp);
        user = user->next;
    }
}

// Broadcast message to all users in a room
void broadcastToRoom(struct room *roomHead, char *roomname, char *message, int sender_socket) {
    struct room *room = findRoom(roomHead, roomname);
    
    if(room == NULL) {
        return;
    }
    
    struct node *user = room->users;
    while(user != NULL) {
        if(user->socket != sender_socket) {
            send(user->socket, message, strlen(message), 0);
        }
        user = user->next;
    }
}

/////////////////// CONNECTION FUNCTIONS /////////////////////////

// Add a direct connection between two users
struct connection* addConnection(struct connection *head, int socket1, int socket2, char *user1, char *user2) {
    // Check if connection already exists
    if(areConnected(head, socket1, socket2)) {
        printf("Users already connected\n");
        return head;
    }
    
    // Create new connection
    struct connection *newConn = (struct connection*) malloc(sizeof(struct connection));
    newConn->user1_socket = socket1;
    newConn->user2_socket = socket2;
    strcpy(newConn->user1_name, user1);
    strcpy(newConn->user2_name, user2);
    newConn->next = head;
    
    return newConn;
}

// Remove a direct connection
struct connection* removeConnection(struct connection *head, int socket1, int socket2) {
    struct connection *current = head;
    struct connection *previous = NULL;
    
    while(current != NULL) {
        if((current->user1_socket == socket1 && current->user2_socket == socket2) ||
           (current->user1_socket == socket2 && current->user2_socket == socket1)) {
            
            if(previous == NULL) {
                head = current->next;
            } else {
                previous->next = current->next;
            }
            
            free(current);
            return head;
        }
        
        previous = current;
        current = current->next;
    }
    
    return head;
}

// Remove all connections for a user
struct connection* removeAllUserConnections(struct connection *head, int socket) {
    struct connection *current = head;
    struct connection *previous = NULL;
    struct connection *temp;
    
    while(current != NULL) {
        if(current->user1_socket == socket || current->user2_socket == socket) {
            temp = current;
            
            if(previous == NULL) {
                head = current->next;
                current = head;
            } else {
                previous->next = current->next;
                current = current->next;
            }
            
            free(temp);
        } else {
            previous = current;
            current = current->next;
        }
    }
    
    return head;
}

// Check if two users are connected
bool areConnected(struct connection *head, int socket1, int socket2) {
    struct connection *current = head;
    
    while(current != NULL) {
        if((current->user1_socket == socket1 && current->user2_socket == socket2) ||
           (current->user1_socket == socket2 && current->user2_socket == socket1)) {
            return true;
        }
        current = current->next;
    }
    
    return false;
}

// Get all connected users for a socket
void getConnectedUsers(struct connection *head, int socket, int *connected, int *count) {
    struct connection *current = head;
    *count = 0;
    
    while(current != NULL) {
        if(current->user1_socket == socket) {
            connected[(*count)++] = current->user2_socket;
        } else if(current->user2_socket == socket) {
            connected[(*count)++] = current->user1_socket;
        }
        current = current->next;
    }
}

// Broadcast message to all direct connections
void broadcastToConnections(struct connection *connHead, int sender_socket, char *message) {
    int connected[100];
    int count;
    
    getConnectedUsers(connHead, sender_socket, connected, &count);
    
    for(int i = 0; i < count; i++) {
        send(connected[i], message, strlen(message), 0);
    }
}