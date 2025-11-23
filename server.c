#include "server.h"

int chat_serv_sock_fd; //server socket

/////////////////////////////////////////////
// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE

int numReaders = 0; // keep count of the number of readers

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;  // mutex lock
pthread_mutex_t rw_lock = PTHREAD_MUTEX_INITIALIZER;  // read/write lock

/////////////////////////////////////////////

char const *server_MOTD = "Thanks for connecting to the BisonChat Server.\n\nchat>";

struct node *head = NULL;
struct room *roomHead = NULL;
struct connection *connectionHead = NULL;

int main(int argc, char **argv) {

   signal(SIGINT, sigintHandler);
    
   //////////////////////////////////////////////////////
   // Create the default room for all clients to join when 
   // initially connecting
   pthread_mutex_lock(&rw_lock);
   roomHead = createRoom(roomHead, DEFAULT_ROOM);
   pthread_mutex_unlock(&rw_lock);
   
   printf("Created default room: %s\n", DEFAULT_ROOM);
   //////////////////////////////////////////////////////

   // Open server socket
   chat_serv_sock_fd = get_server_socket();

   // step 3: get ready to accept connections
   if(start_server(chat_serv_sock_fd, BACKLOG) == -1) {
      printf("start server error\n");
      exit(1);
   }
   
   printf("Server Launched! Listening on PORT: %d\n", PORT);
    
   //Main execution loop
   while(1) {
      //Accept a connection, start a thread
      int new_client = accept_client(chat_serv_sock_fd);
      if(new_client != -1) {
         pthread_t new_client_thread;
         pthread_create(&new_client_thread, NULL, client_receive, (void *)&new_client);
         pthread_detach(new_client_thread);  // Detach thread to avoid memory leaks
      }
   }

   close(chat_serv_sock_fd);
}


int get_server_socket() {
    int opt = TRUE;   
    int master_socket;
    struct sockaddr_in address; 
    
    //create a master socket  
    if( (master_socket = socket(AF_INET , SOCK_STREAM , 0)) == 0)   
    {   
        perror("socket failed");   
        exit(EXIT_FAILURE);   
    }   
     
    //set master socket to allow multiple connections  
    if( setsockopt(master_socket, SOL_SOCKET, SO_REUSEADDR, (char *)&opt,  
          sizeof(opt)) < 0 )   
    {   
        perror("setsockopt");   
        exit(EXIT_FAILURE);   
    }   
     
    //type of socket created  
    address.sin_family = AF_INET;   
    address.sin_addr.s_addr = INADDR_ANY;   
    address.sin_port = htons( PORT );   
         
    //bind the socket to localhost port 8888  
    if (bind(master_socket, (struct sockaddr *)&address, sizeof(address))<0)   
    {   
        perror("bind failed");   
        exit(EXIT_FAILURE);   
    }   

   return master_socket;
}


int start_server(int serv_socket, int backlog) {
   int status = 0;
   if ((status = listen(serv_socket, backlog)) == -1) {
      printf("socket listen error\n");
   }
   return status;
}


int accept_client(int serv_sock) {
   int reply_sock_fd = -1;
   socklen_t sin_size = sizeof(struct sockaddr_storage);
   struct sockaddr_storage client_addr;

   // accept a connection request from a client
   if ((reply_sock_fd = accept(serv_sock,(struct sockaddr *)&client_addr, &sin_size)) == -1) {
      printf("socket accept error\n");
   }
   return reply_sock_fd;
}


/* Handle SIGINT (CTRL+C) */
void sigintHandler(int sig_num) {
   printf("\n\n========================================\n");
   printf("Server shutting down gracefully...\n");
   printf("========================================\n");

   //////////////////////////////////////////////////////////
   // Closing client sockets and freeing memory from user list
   
   pthread_mutex_lock(&rw_lock);
   
   // Send shutdown message to all connected users
   struct node *current = head;
   char shutdown_msg[] = "\n\n*** SERVER IS SHUTTING DOWN ***\n";
   while(current != NULL) {
      send(current->socket, shutdown_msg, strlen(shutdown_msg), 0);
      close(current->socket);
      current = current->next;
   }
   
   // Free user list
   printf("Cleaning up user list...\n");
   while(head != NULL) {
      struct node *temp = head;
      head = head->next;
      free(temp);
   }
   
   // Free room list
   printf("Cleaning up room list...\n");
   while(roomHead != NULL) {
      struct room *tempRoom = roomHead;
      
      // Free users in each room
      while(tempRoom->users != NULL) {
         struct node *tempUser = tempRoom->users;
         tempRoom->users = tempRoom->users->next;
         free(tempUser);
      }
      
      roomHead = roomHead->next;
      free(tempRoom);
   }
   
   // Free connection list
   printf("Cleaning up connections...\n");
   while(connectionHead != NULL) {
      struct connection *tempConn = connectionHead;
      connectionHead = connectionHead->next;
      free(tempConn);
   }
   
   pthread_mutex_unlock(&rw_lock);
   
   // Destroy mutexes
   pthread_mutex_destroy(&mutex);
   pthread_mutex_destroy(&rw_lock);
   
   //////////////////////////////////////////////////////////

   printf("--------CLOSING SERVER--------\n");

   close(chat_serv_sock_fd);
   exit(0);
}