void Target(void);

int main(void) {
  int x = 0;
  loop:
      x++;
  if (x < 5) {
    goto loop;
  }
  Target();
  return x;
}