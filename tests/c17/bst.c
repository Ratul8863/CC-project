#include <stdio.h>
#include <stdlib.h>
struct Tree { int key; struct Tree *left, *right; };
struct Tree *insert(struct Tree *t, int k) {
    if (!t) { t = calloc(1, sizeof(struct Tree)); t->key = k; return t; }
    if (k < t->key) t->left = insert(t->left, k);
    else if (k > t->key) t->right = insert(t->right, k);
    return t;
}
void inorder(struct Tree *t) { if (!t) return; inorder(t->left); printf("%d ", t->key); inorder(t->right); }
int height(struct Tree *t) { if (!t) return 0; int l = height(t->left), r = height(t->right); return 1 + (l > r ? l : r); }
int contains(struct Tree *t, int k) { while (t) { if (k == t->key) return 1; t = k < t->key ? t->left : t->right; } return 0; }
void destroy(struct Tree *t) { if (t) { destroy(t->left); destroy(t->right); free(t); } }
int main(void) {
    int keys[] = {50, 30, 70, 20, 40, 60, 80, 35, 30};
    struct Tree *root = NULL;
    for (int i = 0; i < 9; i++) root = insert(root, keys[i]);
    inorder(root);
    printf("\nheight=%d has40=%d has45=%d\n", height(root), contains(root, 40), contains(root, 45));
    destroy(root);
    return 0;
}
