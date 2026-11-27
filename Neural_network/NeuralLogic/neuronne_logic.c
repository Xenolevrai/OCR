#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LEARNING_RATE 0.1
#define EPOCHS 50000

#define NB_INPUTS 2
#define NB_HIDDENS 2
#define NB_OUTPUTS 1
#define NB_EXAMPLES 4

double W_input_hidden[NB_INPUTS][NB_HIDDENS];
double B_hidden[NB_HIDDENS];

double W_hidden_output[NB_HIDDENS][NB_OUTPUTS];
double B_output[NB_OUTPUTS];

void flush_input() {
  int c;
  while ((c = getchar()) != '\n' && c != EOF) {
  }
}

double sigmoid(double i) { return 1.0 / (1.0 + exp(-i)); }

double sigmoid_derivative(double output) { return output * (1.0 - output); }

void model(double input[NB_INPUTS], double hidden_output[NB_HIDDENS],
           double output[NB_OUTPUTS]) {
  for (int j = 0; j < NB_HIDDENS; j++) {
    double sum = 0.0;
    for (int i = 0; i < NB_INPUTS; i++) {
      sum += input[i] * W_input_hidden[i][j];
    }
    hidden_output[j] = sigmoid(sum + B_hidden[j]);
  }

  for (int k = 0; k < NB_OUTPUTS; k++) {
    double sum = 0.0;
    for (int j = 0; j < NB_HIDDENS; j++) {
      sum += hidden_output[j] * W_hidden_output[j][k];
    }
    output[k] = sigmoid(sum + B_output[k]);
  }
}

double log_loss(double pred[NB_OUTPUTS], double y[NB_OUTPUTS]) {
  double loss = 0.0;
  for (int i = 0; i < NB_OUTPUTS; i++) {
    double p = fmin(fmax(pred[i], 1e-15), 1.0 - 1e-15);
    loss += -(y[i]) * log(p) - (1 - y[i]) * log(1 - p);
  }
  return loss;
}

void gradients(double input[NB_INPUTS], double target[NB_OUTPUTS]) {
  double hidden_output[NB_HIDDENS];
  double output[NB_OUTPUTS];

  model(input, hidden_output, output);

  double delta_output[NB_OUTPUTS];
  for (int k = 0; k < NB_OUTPUTS; k++) {
    double error = target[k] - output[k];
    delta_output[k] = error * sigmoid_derivative(output[k]);
  }

  double delta_hidden[NB_HIDDENS];
  for (int j = 0; j < NB_HIDDENS; j++) {
    double sum_error = 0.0;
    for (int k = 0; k < NB_OUTPUTS; k++) {
      sum_error += delta_output[k] * W_hidden_output[j][k];
    }
    delta_hidden[j] = sum_error * sigmoid_derivative(hidden_output[j]);
  }

  for (int j = 0; j < NB_HIDDENS; j++) {
    for (int k = 0; k < NB_OUTPUTS; k++) {
      W_hidden_output[j][k] +=
          LEARNING_RATE * delta_output[k] * hidden_output[j];
    }
    B_output[0] += LEARNING_RATE * delta_output[0];
  }

  for (int i = 0; i < NB_INPUTS; i++) {
    for (int j = 0; j < NB_HIDDENS; j++) {
      W_input_hidden[i][j] += LEARNING_RATE * delta_hidden[j] * input[i];
    }
  }
  for (int j = 0; j < NB_HIDDENS; j++) {
    B_hidden[j] += LEARNING_RATE * delta_hidden[j];
  }
}

int eval_expr(const char *expr, int A, int B) {
  char ops[512];
  int top_ops = 0;
  int vals[512];
  int top_vals = 0;

  size_t len = strlen(expr);
  for (size_t i = 0; i < len; ++i) {
    char c = expr[i];
    if (isspace((unsigned char)c))
      continue;

    if (c == '0' || c == '1') {
      vals[top_vals++] = (c == '1');
      continue;
    }

    if (toupper((unsigned char)c) == 'A') {
      vals[top_vals++] = A;
      continue;
    }
    if (toupper((unsigned char)c) == 'B') {
      vals[top_vals++] = B;
      continue;
    }

    if (c == '!' || (toupper((unsigned char)c) == 'N' && i + 2 < len &&
                     tolower((unsigned char)expr[i + 1]) == 'o' &&
                     tolower((unsigned char)expr[i + 2]) == 't')) {
      if (toupper((unsigned char)c) == 'N')
        i += 2;
      ops[top_ops++] = '!';
      continue;
    }

    if (c == '(') {
      ops[top_ops++] = '(';
      continue;
    }

    if (c == ')') {
      while (top_ops > 0 && ops[top_ops - 1] != '(') {
        char op = ops[--top_ops];
        if (op == '!') {
          if (top_vals < 1)
            return 0;
          int a = vals[--top_vals];
          vals[top_vals++] = !a;
        } else {
          if (top_vals < 2)
            return 0;
          int b = vals[--top_vals];
          int a = vals[--top_vals];
          if (op == '&')
            vals[top_vals++] = a && b;
          else if (op == '|')
            vals[top_vals++] = a || b;
        }
      }
      if (top_ops > 0 && ops[top_ops - 1] == '(')
        top_ops--;
      continue;
    }

    if (c == '.' || c == '&' || c == '+' || c == '|') {
      char cur_op = (c == '.' || c == '&') ? '&' : '|';
      while (top_ops > 0) {
        char top = ops[top_ops - 1];
        if (top == '(')
          break;
        int prec_top =
            (top == '!') ? 3 : (top == '&' ? 2 : (top == '|' ? 1 : 0));
        int prec_cur = (cur_op == '&') ? 2 : 1;
        if (prec_top >= prec_cur) {
          char op = ops[--top_ops];
          if (op == '!') {
            if (top_vals < 1)
              return 0;
            int a = vals[--top_vals];
            vals[top_vals++] = !a;
          } else {
            if (top_vals < 2)
              return 0;
            int b = vals[--top_vals];
            int a = vals[--top_vals];
            if (op == '&')
              vals[top_vals++] = a && b;
            else if (op == '|')
              vals[top_vals++] = a || b;
          }
        } else
          break;
      }
      ops[top_ops++] = cur_op;
      continue;
    }
  }

  while (top_ops > 0) {
    char op = ops[--top_ops];
    if (op == '!') {
      if (top_vals < 1)
        return 0;
      int a = vals[--top_vals];
      vals[top_vals++] = !a;
    } else {
      if (top_vals < 2)
        return 0;
      int b = vals[--top_vals];
      int a = vals[--top_vals];
      if (op == '&')
        vals[top_vals++] = a && b;
      else if (op == '|')
        vals[top_vals++] = a || b;
    }
  }

  if (top_vals == 0)
    return 0;
  return vals[--top_vals];
}

void init_weights() {
  srand(time(NULL));
  for (int i = 0; i < NB_INPUTS; i++) {
    for (int j = 0; j < NB_HIDDENS; j++) {
      W_input_hidden[i][j] = ((double)rand() / RAND_MAX - 0.5);
    }
  }
  for (int i = 0; i < NB_HIDDENS; i++) {
    B_hidden[i] = ((double)rand() / RAND_MAX - 0.5);
    for (int j = 0; j < NB_OUTPUTS; j++) {
      W_hidden_output[i][j] = ((double)rand() / RAND_MAX - 0.5);
    }
  }
  for (int i = 0; i < NB_OUTPUTS; i++) {
    B_output[i] = ((double)rand() / RAND_MAX - 0.5);
  }
}

int predict(double input[NB_INPUTS]) {
  double hidden_output[NB_HIDDENS];
  double output[NB_OUTPUTS];
  model(input, hidden_output, output);
  return (output[0] >= 0.5) ? 1 : 0;
}

void save_weights() {
  FILE *file = fopen("weight.txt", "w");
  if (file != NULL) {
    for (int i = 0; i < NB_INPUTS; i++)
      for (int j = 0; j < NB_HIDDENS; j++)
        fprintf(file, "%lf\n", W_input_hidden[i][j]);
    for (int j = 0; j < NB_HIDDENS; j++)
      fprintf(file, "%lf\n", B_hidden[j]);
    for (int j = 0; j < NB_HIDDENS; j++)
      for (int k = 0; k < NB_OUTPUTS; k++)
        fprintf(file, "%lf\n", W_hidden_output[j][k]);
    for (int k = 0; k < NB_OUTPUTS; k++)
      fprintf(file, "%lf\n", B_output[k]);

    fclose(file);
    printf("\nWeights saved in 'weight.txt'.\n");
  }
}

int load_weights() {
  FILE *file = fopen("weight.txt", "r");
  if (file == NULL)
    return 0;

  for (int i = 0; i < NB_INPUTS; i++)
    for (int j = 0; j < NB_HIDDENS; j++)
      if (fscanf(file, "%lf", &W_input_hidden[i][j]) != 1) {
        fclose(file);
        return 0;
      }
  for (int j = 0; j < NB_HIDDENS; j++)
    if (fscanf(file, "%lf", &B_hidden[j]) != 1) {
      fclose(file);
      return 0;
    }
  for (int j = 0; j < NB_HIDDENS; j++)
    for (int k = 0; k < NB_OUTPUTS; k++)
      if (fscanf(file, "%lf", &W_hidden_output[j][k]) != 1) {
        fclose(file);
        return 0;
      }
  for (int k = 0; k < NB_OUTPUTS; k++)
    if (fscanf(file, "%lf", &B_output[k]) != 1) {
      fclose(file);
      return 0;
    }

  fclose(file);
  return 1;
}

int main() {
  int choice;
  printf("=== Logical Neural Network ===\n");
  printf("1 - Train the network\n");
  printf("2 - Use the network (prediction)\n");
  printf("Your choice: ");
  if (scanf("%d", &choice) != 1) {
    printf("Invalid choice.\n");
    return 1;
  }

  flush_input();

  if (choice == 1) {
    char expr[100];
    printf("Enter the expression to train (e.g.: A+B, A.B, NOT(A).B): ");
    fgets(expr, sizeof(expr), stdin);
    expr[strcspn(expr, "\n")] = 0;

    int hasA = strchr(expr, 'A') || strchr(expr, 'a');
    int hasB = strchr(expr, 'B') || strchr(expr, 'b');

    int real_examples = (hasA || hasB) ? NB_EXAMPLES : 1;

    int combinations[NB_EXAMPLES][NB_INPUTS] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
    double X[NB_EXAMPLES][NB_INPUTS];
    double Y[NB_EXAMPLES][NB_OUTPUTS];

    for (int i = 0; i < real_examples; i++) {
      X[i][0] = combinations[i][0];
      X[i][1] = combinations[i][1];
      Y[i][0] = eval_expr(expr, combinations[i][0], combinations[i][1]);
    }

    init_weights();

    for (int epoch = 0; epoch < EPOCHS; epoch++) {
      for (int i = 0; i < real_examples; i++) {
        gradients(X[i], Y[i]);
      }
    }

    save_weights();

    printf("\n--- Training complete ---\n");
    printf("Expression: %s\n", expr);

    double total_loss = 0.0;
    int nb_display_tests = (hasA || hasB) ? NB_EXAMPLES : 1;

    for (int i = 0; i < nb_display_tests; i++) {
      double expected_y_i[NB_OUTPUTS] = {
          eval_expr(expr, combinations[i][0], combinations[i][1])};

      double test_input[NB_INPUTS] = {(double)combinations[i][0],
                                      (double)combinations[i][1]};
      double hidden_output[NB_HIDDENS];
      double output[NB_OUTPUTS];
      model(test_input, hidden_output, output);

      printf("A=%d, B=%d -> expected_y=%.0f, predicted_y=%d\n",
             combinations[i][0], combinations[i][1], expected_y_i[0],
             predict(test_input));
      total_loss += log_loss(output, expected_y_i);
    }

    printf("Average Loss: %.6f\n", total_loss / NB_EXAMPLES);

  } else if (choice == 2) {
    if (!load_weights()) {
      printf("Error: cannot load 'weights.txt'. Train the network first "
             "(choice 1).\n");
      return 1;
    }

    char expr[100];
    printf("Enter the expression to predict (e.g.: A.B, NOT(A)+B): ");
    fgets(expr, sizeof(expr), stdin);
    expr[strcspn(expr, "\n")] = 0;

    int A = 0, B = 0;
    int hasA = strchr(expr, 'A') || strchr(expr, 'a');
    int hasB = strchr(expr, 'B') || strchr(expr, 'b');

    if (hasA) {
      printf("Value of A (0/1): ");
      if (scanf("%d", &A) != 1) {
        printf("Invalid input for A.\n");
        return 1;
      }
      flush_input();
    }
    if (hasB) {
      printf("Value of B (0/1): ");
      if (scanf("%d", &B) != 1) {
        printf("Invalid input for B.\n");
        return 1;
      }
      flush_input();
    }

    double input[NB_INPUTS] = {(double)A, (double)B};
    double expected_y = eval_expr(expr, A, B);

    double hidden_output[NB_HIDDENS];
    double output[NB_OUTPUTS];
    model(input, hidden_output, output);
    int predicted_y = predict(input);

    double single_loss = log_loss(output, &expected_y);

    printf("\n--- Result ---\n");
    printf("Expression: %s\n", expr);
    printf("Expected logical value: %.0f\n", expected_y);
    printf("Network output: %d\n", predicted_y);
    printf("Loss: %.6f\n", single_loss);

  } else {
    printf("Invalid choice.\n");
  }

  return 0;
}
