#include "server.h"

#define DEFAULT_ROOM "Lobby"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;
extern struct room *roomHead;
extern struct connection *connectionHead;

extern char *server_MOTD;

// Function to trim whitespace from a string
char *trimwhitespace(char *str) {
    char *end;
    
    // Trim leading space
    while(isspace((unsigned char)*str)) str++;
    
    if(*str == 0)  // All spaces?
        return str;
    
    // Trim trailing space
    end = str + strlen(str) - 1;
    while(end > str && isspace((unsigned char)*end)) end--;
    
    // Write new null terminator character
    end[1] = '\0';
    
    return str;
}

/*
 * Main thread for each client. Receives all messages
 * and passes the data off to the correct function.
 */
void *client_receive(void *ptr) {
    int client = *(int *) ptr;  // socket
    
    int received, i;
    char buffer[MAXBUFF], sbuffer[MAXBUFF];
    char tmpbuf[MAXBUFF];
    char cmd[MAXBUFF], username[30];
    char *arguments[80];
    
    struct node *currentUser;
    
    // Send Welcome Message
    send(client, server_MOTD, strlen(server_MOTD), 0);
    
    // Creating the guest user name
    sprintf(username, "guest%d", client);
    
    // Add user to global user list (WRITE operation)
    pthread_mutex_lock(&rw_lock);
    head = insertFirstU(head, client, username);
    // Add the GUEST to the DEFAULT ROOM (i.e. Lobby)
    roomHead = addUserToRoom(roomHead, DEFAULT_ROOM, client, username);
    pthread_mutex_unlock(&rw_lock);
    
    printf("User %s connected (socket: %d)\n", username, client);
    
    // Main client loop
    while (1) {
        memset(buffer, 0, MAXBUFF);
        
        if ((received = read(client, buffer, MAXBUFF)) > 0) {
            buffer[received] = '\0';
            strcpy(cmd, buffer);
            strcpy(sbuffer, buffer);
            
            // Remove newlines and carriage returns
            for(int j = 0; j < strlen(buffer); j++) {
                if(buffer[j] == '\n' || buffer[j] == '\r') {
                    buffer[j] = '\0';
                }
            }
            
            // Tokenize the input
            arguments[0] = strtok(cmd, delimiters);
            
            if(arguments[0] == NULL) {
                continue;
            }
            
            // Get remaining tokens
            i = 0;
            while(arguments[i] != NULL && i < 79) {
                arguments[++i] = strtok(NULL, delimiters);
                if(i > 0 && arguments[i-1] != NULL) {
                    strcpy(arguments[i-1], trimwhitespace(arguments[i-1]));
                }
            }
            
            /////////////////////////////////////////////////////
            // Execute commands
            
            if(strcmp(arguments[0], "create") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: create <room>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // WRITE operation
                    pthread_mutex_lock(&rw_lock);
                    roomHead = createRoom(roomHead, arguments[1]);
                    pthread_mutex_unlock(&rw_lock);
                    
                    sprintf(buffer, "Room '%s' created successfully.\n", arguments[1]);
                    send(client, buffer, strlen(buffer), 0);
                    printf("User %s created room: %s\n", username, arguments[1]);
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "join") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: join <room>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // WRITE operation
                    pthread_mutex_lock(&rw_lock);
                    struct room *room = findRoom(roomHead, arguments[1]);
                    if(room == NULL) {
                        pthread_mutex_unlock(&rw_lock);
                        sprintf(buffer, "Room '%s' does not exist.\n", arguments[1]);
                    } else {
                        roomHead = addUserToRoom(roomHead, arguments[1], client, username);
                        pthread_mutex_unlock(&rw_lock);
                        sprintf(buffer, "Joined room '%s'.\n", arguments[1]);
                        printf("User %s joined room: %s\n", username, arguments[1]);
                    }
                    send(client, buffer, strlen(buffer), 0);
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "leave") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: leave <room>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // WRITE operation
                    pthread_mutex_lock(&rw_lock);
                    roomHead = removeUserFromRoom(roomHead, arguments[1], client);
                    pthread_mutex_unlock(&rw_lock);
                    
                    sprintf(buffer, "Left room '%s'.\n", arguments[1]);
                    send(client, buffer, strlen(buffer), 0);
                    printf("User %s left room: %s\n", username, arguments[1]);
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "connect") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: connect <user>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // READ then WRITE operation
                    pthread_mutex_lock(&mutex);
                    numReaders++;
                    if(numReaders == 1) {
                        pthread_mutex_lock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    struct node *targetUser = findU(head, arguments[1]);
                    
                    pthread_mutex_lock(&mutex);
                    numReaders--;
                    if(numReaders == 0) {
                        pthread_mutex_unlock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    if(targetUser == NULL) {
                        sprintf(buffer, "User '%s' not found.\n", arguments[1]);
                    } else if(targetUser->socket == client) {
                        sprintf(buffer, "Cannot connect to yourself.\n");
                    } else {
                        // WRITE operation
                        pthread_mutex_lock(&rw_lock);
                        connectionHead = addConnection(connectionHead, client, targetUser->socket, 
                                                      username, targetUser->username);
                        pthread_mutex_unlock(&rw_lock);
                        
                        sprintf(buffer, "Connected to user '%s'.\n", arguments[1]);
                        printf("User %s connected to: %s\n", username, arguments[1]);
                        
                        // Notify the other user
                        char notify[MAXBUFF];
                        sprintf(notify, "\n*** %s has connected to you ***\nchat>", username);
                        send(targetUser->socket, notify, strlen(notify), 0);
                    }
                    send(client, buffer, strlen(buffer), 0);
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "disconnect") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: disconnect <user>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // READ then WRITE operation
                    pthread_mutex_lock(&mutex);
                    numReaders++;
                    if(numReaders == 1) {
                        pthread_mutex_lock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    struct node *targetUser = findU(head, arguments[1]);
                    
                    pthread_mutex_lock(&mutex);
                    numReaders--;
                    if(numReaders == 0) {
                        pthread_mutex_unlock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    if(targetUser == NULL) {
                        sprintf(buffer, "User '%s' not found.\n", arguments[1]);
                    } else {
                        // WRITE operation
                        pthread_mutex_lock(&rw_lock);
                        connectionHead = removeConnection(connectionHead, client, targetUser->socket);
                        pthread_mutex_unlock(&rw_lock);
                        
                        sprintf(buffer, "Disconnected from user '%s'.\n", arguments[1]);
                        send(client, buffer, strlen(buffer), 0);
                        printf("User %s disconnected from: %s\n", username, arguments[1]);
                        
                        // Notify the other user
                        char notify[MAXBUFF];
                        sprintf(notify, "\n*** %s has disconnected from you ***\nchat>", username);
                        send(targetUser->socket, notify, strlen(notify), 0);
                    }
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "rooms") == 0) {
                // READ operation - multiple readers allowed
                pthread_mutex_lock(&mutex);
                numReaders++;
                if(numReaders == 1) {
                    pthread_mutex_lock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                listRooms(roomHead, buffer);
                
                pthread_mutex_lock(&mutex);
                numReaders--;
                if(numReaders == 0) {
                    pthread_mutex_unlock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                strcat(buffer, "\nchat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "users") == 0) {
                // READ operation - multiple readers allowed
                pthread_mutex_lock(&mutex);
                numReaders++;
                if(numReaders == 1) {
                    pthread_mutex_lock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                listAllUsers(head, buffer);
                
                pthread_mutex_lock(&mutex);
                numReaders--;
                if(numReaders == 0) {
                    pthread_mutex_unlock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                strcat(buffer, "\nchat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "login") == 0) {
                if(arguments[1] == NULL) {
                    sprintf(buffer, "Usage: login <username>\n");
                    send(client, buffer, strlen(buffer), 0);
                } else {
                    // Check if username is already taken
                    pthread_mutex_lock(&mutex);
                    numReaders++;
                    if(numReaders == 1) {
                        pthread_mutex_lock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    struct node *existing = findU(head, arguments[1]);
                    
                    pthread_mutex_lock(&mutex);
                    numReaders--;
                    if(numReaders == 0) {
                        pthread_mutex_unlock(&rw_lock);
                    }
                    pthread_mutex_unlock(&mutex);
                    
                    if(existing != NULL) {
                        sprintf(buffer, "Username '%s' is already taken.\n", arguments[1]);
                        send(client, buffer, strlen(buffer), 0);
                    } else {
                        // WRITE operation - update username
                        pthread_mutex_lock(&rw_lock);
                        
                        // Update in global user list
                        head = updateUsername(head, client, arguments[1]);
                        
                        // Update in all rooms
                        struct room *room = roomHead;
                        while(room != NULL) {
                            struct node *user = room->users;
                            while(user != NULL) {
                                if(user->socket == client) {
                                    strcpy(user->username, arguments[1]);
                                }
                                user = user->next;
                            }
                            room = room->next;
                        }
                        
                        // Update in connections
                        struct connection *conn = connectionHead;
                        while(conn != NULL) {
                            if(conn->user1_socket == client) {
                                strcpy(conn->user1_name, arguments[1]);
                            }
                            if(conn->user2_socket == client) {
                                strcpy(conn->user2_name, arguments[1]);
                            }
                            conn = conn->next;
                        }
                        
                        pthread_mutex_unlock(&rw_lock);
                        
                        printf("User %s changed name to: %s\n", username, arguments[1]);
                        strcpy(username, arguments[1]);
                        sprintf(buffer, "Logged in as '%s'.\n", arguments[1]);
                        send(client, buffer, strlen(buffer), 0);
                    }
                }
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "help") == 0) {
                sprintf(buffer, "\n===== Available Commands =====\n"
                       "login <username> - login with username\n"
                       "create <room> - create a room\n"
                       "join <room> - join a room\n"
                       "leave <room> - leave a room\n"
                       "users - list all users\n"
                       "rooms - list all rooms\n"
                       "connect <user> - connect to user (DM)\n"
                       "disconnect <user> - disconnect from user\n"
                       "exit/logout - exit chat\n"
                       "help - show this help\n\n"
                       "chat>");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0) {
                printf("User %s disconnecting...\n", username);
                
                // WRITE operation - remove user from everything
                pthread_mutex_lock(&rw_lock);
                
                // Remove from all rooms
                roomHead = removeUserFromAllRooms(roomHead, client);
                
                // Remove all direct connections
                connectionHead = removeAllUserConnections(connectionHead, client);
                
                // Remove from global user list
                head = deleteUser(head, client);
                
                pthread_mutex_unlock(&rw_lock);
                
                sprintf(buffer, "Goodbye!\n");
                send(client, buffer, strlen(buffer), 0);
                close(client);
                break;  // Exit the while loop
            }
            else {
                /////////////////////////////////////////////////////////////
                // Sending a message to rooms and direct connections
                
                sprintf(tmpbuf, "\n::%s> %s\nchat>", username, sbuffer);
                strcpy(sbuffer, tmpbuf);
                
                // READ operation for getting recipients
                pthread_mutex_lock(&mutex);
                numReaders++;
                if(numReaders == 1) {
                    pthread_mutex_lock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                // Send to all rooms the user is in
                struct room *room = roomHead;
                int sent = 0;
                while(room != NULL) {
                    struct node *user = room->users;
                    int inRoom = 0;
                    
                    // Check if sender is in this room
                    while(user != NULL) {
                        if(user->socket == client) {
                            inRoom = 1;
                            break;
                        }
                        user = user->next;
                    }
                    
                    // If sender is in room, broadcast to all other users in room
                    if(inRoom) {
                        user = room->users;
                        while(user != NULL) {
                            if(user->socket != client) {
                                send(user->socket, sbuffer, strlen(sbuffer), 0);
                                sent = 1;
                            }
                            user = user->next;
                        }
                    }
                    
                    room = room->next;
                }
                
                // Send to all direct connections
                int connected[100];
                int count;
                getConnectedUsers(connectionHead, client, connected, &count);
                
                for(int j = 0; j < count; j++) {
                    send(connected[j], sbuffer, strlen(sbuffer), 0);
                    sent = 1;
                }
                
                pthread_mutex_lock(&mutex);
                numReaders--;
                if(numReaders == 0) {
                    pthread_mutex_unlock(&rw_lock);
                }
                pthread_mutex_unlock(&mutex);
                
                if(!sent) {
                    sprintf(buffer, "You are not in any rooms or connected to any users.\n");
                    send(client, buffer, strlen(buffer), 0);
                }
            }
            
            memset(buffer, 0, MAXBUFF);
        }
        else if(received == 0) {
            // Connection closed by client
            printf("User %s disconnected unexpectedly.\n", username);
            
            // Clean up user from all data structures
            pthread_mutex_lock(&rw_lock);
            roomHead = removeUserFromAllRooms(roomHead, client);
            connectionHead = removeAllUserConnections(connectionHead, client);
            head = deleteUser(head, client);
            pthread_mutex_unlock(&rw_lock);
            
            close(client);
            break;
        }
        else {
            // Error in receiving
            perror("recv error");
            break;
        }
    }
    
    return NULL;
}