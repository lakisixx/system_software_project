#include <unistd.h>
#include <termios.h>
#include <fcntl.h>

void setup_terminal(){
  termios t;
  tcgetattr(STDIN_FILENO, &t);

  t.c_lflag &= ~(ICANON | ECHO);
  tcsetattr(STDIN_FILENO, TCSANOW, &t);

  int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
  fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
}

void reset_terminal(){
  termios t;
    tcgetattr(STDIN_FILENO, &t);

    t.c_lflag |= (ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &t);

    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, flags & ~O_NONBLOCK);
}

bool nonblocking_read(char* out){
  char c;
  ssize_t n = read(STDIN_FILENO, &c, 1);
  if(n > 0){
    *out = c;
    return true;
  }
  return false;
}

