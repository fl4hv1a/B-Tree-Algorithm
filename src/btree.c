#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#define T_PARAM 2 // O parâmetro `T` da árvore B (define o máximo e mínimo de chaves em um nó e deve ser >= 2)
#define TAB_SIZE 4          // Quantos espaços devem ser utilizados para representar um "TAB" no terminal
// #define SHOW_STEPS       // A existência dessa diretiva controla a impressão detalhada dos testes

typedef struct Node {
    int keys[2*T_PARAM-1]; // Arranjo de chaves presentes nesse nó
    int keys_size; // Quantas chaves existem no arranjo de chaves desse nó
    struct Node *parent; // Ponteiro para o nó pai desse nó
    struct Node *childs[2*T_PARAM]; // Arranjo de ponteiros para os filhos desse nó
    bool isLeaf; // Rastreia se esse nó é uma folha
} Node;

typedef struct BTree {
    Node *root; // Raíz da árvore
} BTree;

typedef struct BTreeSearchResult {
    Node *node; // Ponteiro para o nó onde a chave foi encontrada (ou `NULL`)
    int index;  // Índice da chave no arranjo de chaves do nó (ou `-1`, se não encontrada)
} BTreeSearchResult;

/**
 * @brief Encontra o maior entre dois inteiros.
 * 
 * @param[in] a O primeiro inteiro a ser comparado.
 * @param[in] b O segundo inteiro a ser comparado.
 * 
 * @retval - `a`: se `a > b`;
 * @retval - `b`: se `a <= b`.
 */
int max(const int a, const int b) {
    return (a > b) ? a : b;
}

/**
 * @brief Aloca um nó na memória heap.
 * 
 * @param[in] isLeaf Valor booleano definindo se o nó será folha ou não.
 * 
 * @return Ponteiro para o nó alocado, ou NULL em caso de falha na alocação.
 */
Node *node_alloc(bool isLeaf) {
    Node *n = (Node *) calloc(1, sizeof(Node));

    if (n) {
        n->isLeaf = isLeaf;
    }

    return n;
}

/**
 * @brief Desaloca um nó previamente alocado com node_alloc().
 * 
 * @param[in] n Ponteiro para o nó a ser desalocado.
 */
void node_free(Node *n) {
    free(n);
}

/**
 * @brief Encontra o nó à esquerda de uma chave em um nó de uma árvore B.
 * 
 * @param[in] x Ponteiro para o nó que se deseja encontrar o filho à esquerda.
 * 
 * @returns Ponteiro para o nó filho à esquerda da chave especificada.
 */
Node *getLeft(Node *x, int keyIndex) {
    if (x) {
        x = x->childs[keyIndex];
    }

    return x;
}

/**
 * @brief Encontra o nó à direita de uma chave em um nó de uma árvore B.
 * 
 * @param[in] x Ponteiro para o nó que se deseja encontrar o filho à direita.
 * 
 * @returns Ponteiro para o nó filho à direita da chave especificada.
 */
Node *getRight(Node *x, int keyIndex) {
    if (x) {
        x = x->childs[keyIndex + 1];
    }

    return x;
}

/**
 * @brief Busca e retorna a menor chave contida em uma subárvore B.
 * 
 * @param[in] x Ponteiro não-nulo para o nó raiz da subárvore alvo.
 * 
 * @returns A menor chave inteira encontrada na subárvore.
 */
int btree_minimum(Node *x) {
    // Desce sempre pelo filho mais à esquerda até alcançar uma folha
    while (!x->isLeaf) {
        x = x->childs[0];
    }

    return x->keys[0]; // Retorna a primeira chave do nó (a menor)
}

/**
 * @brief Busca e retorna a maior chave contida em uma subárvore B.
 * 
 * @param[in] x Ponteiro não-nulo para o nó raiz da subárvore alvo.
 * 
 * @returns A maior chave inteira encontrada na subárvore.
 */
int btree_maximum(Node *x) {
    // Desce sempre pelo filho mais à direita até alcançar uma folha
    while (!x->isLeaf) {
        x = x->childs[x->keys_size];
    }

    return x->keys[x->keys_size - 1]; // Retorna a última chave do nó (a maior)
}

/**
 * @brief Aloca uma BST vazia na memória heap.
 * 
 * @return Ponteiro para a BST alocada, ou NULL em caso de falha na alocação.
 */
BST *bst_alloc() {
    return (BST *) calloc(1, sizeof(BST));
}

/**
 * @brief Desaloca recursivamente (das folhas até a raíz) uma subárvore composta por nós previamente alocados com node_alloc().
 * 
 * @param[in] n Ponteiro para o nó raíz da subárvore a ser desalocada.
 */
void bst_freeRec(Node *n) {
    if (n) {
        bst_freeRec(n->left);
        bst_freeRec(n->right);
        node_free(n);
    }
}

/**
 * @brief Desaloca uma árvore BST (e todos os seus nós) previamente alocada com bst_alloc().
 * 
 * @param[in] T Ponteiro para a árvore BST a ser desalocada.
 */
void bst_free(BST *T) {
    bst_freeRec(T->root); // Desaloca recursivamente todos os nós

    free(T); // Desaloca a própria estrutura bst
}

/**
 * @brief Busca por uma chave em uma subárvore B.
 * 
 * @param[in] x Ponteiro para o nó raiz da subárvore onde a busca será realizada.
 * @param[in] key Chave a ser buscada.
 * 
 * @return Estrutura `BTreeSearchResult` contendo `{nó, índice}` se encontrada,
 *         ou `{NULL, -1}` caso contrário.
 */
BTreeSearchResult btree_search(Node *x, int key) {
    while (x) {
        int i = 0;

        // Encontra a primeira chave em `x` que seja >= `key`
        while (i < x->keys_size && key > x->keys[i]) {
            i++;
        }

        // Verifica se encontrou a chave exatamente na posição `i`
        if (i < x->keys_size && key == x->keys[i]) {
            return (BTreeSearchResult){ x, i };
        }

        // Se chegou em uma folha e não encontrou, a chave não está na árvore
        if (x->isLeaf) {
            return (BTreeSearchResult){ NULL, -1 };
        }

        // Desce para o filho correspondente ao intervalo da chave
        x = x->childs[i];
    }

    return (BTreeSearchResult){ NULL, -1 };
}

/**
 * @brief Divide um filho cheio de um nó interno de uma Árvore B em dois nós.
 * 
 * @details Recebe um nó interno não-cheio `x` e o índice `i` de um filho `y = x->childs[i]`
 *          que está cheio (`2 * T_PARAM - 1` chaves). Aloca um novo nó `z` para receber a
 *          metade superior das chaves (e filhos, se `y` não for folha), promove a chave
 *          mediana de `y` para a posição `i` de `x` e encaixa `z` como filho `i + 1` de `x`.
 *          Mantém a integridade dos ponteiros `parent` em todos os nós afetados.
 * 
 * @param[in,out] x Ponteiro para o nó pai (não-cheio) onde a chave mediana será inserida.
 * @param[in] i Índice do filho cheio em `x->childs` que será dividido.
 */
void btree_split_child(Node *x, int i) {
    Node *y = x->childs[i]; // Filho cheio que será dividido
    Node *z = node_alloc(y->isLeaf); // Novo nó que receberá a metade direita de `y`
    
    assert(z != NULL); // Verifica falhas de alocação de memória

    z->parent = x; // O novo nó `z` também é filho de `x`
    z->keys_size = T_PARAM - 1; // `z` receberá `T_PARAM - 1` chaves

    // Copia as `T_PARAM - 1` maiores chaves de `y` para `z`
    // (índices `T_PARAM` até `2 * T_PARAM - 2` de `y`)
    for (int j = 0; j < T_PARAM - 1; j++) {
        z->keys[j] = y->keys[j + T_PARAM];
    }

    // Se `y` não for folha, transfere também os `T_PARAM` últimos filhos de `y` para `z`
    if (!y->isLeaf) {
        for (int j = 0; j < T_PARAM; j++) {
            z->childs[j] = y->childs[j + T_PARAM];
            
            if (z->childs[j]) {
                z->childs[j]->parent = z; // Atualiza o pai do filho transferido
            }
            
            y->childs[j + T_PARAM] = NULL; // Limpa a referência antiga em `y`
        }
    }

    // Reduz o tamanho de `y` para manter apenas as `T_PARAM - 1` menores chaves
    // (a chave mediana fica em `y->keys[T_PARAM - 1]`)
    y->keys_size = T_PARAM - 1;

    // Desloca os filhos de `x` à direita de `i` uma posição para abrir espaço para `z`
    for (int j = x->keys_size; j >= i + 1; j--) {
        x->childs[j + 1] = x->childs[j];
    }

    x->childs[i + 1] = z;

    // Desloca as chaves de `x` a partir de `i` uma posição à direita para receber a mediana
    for (int j = x->keys_size - 1; j >= i; j--) {
        x->keys[j + 1] = x->keys[j];
    }

    // Promove a chave mediana de `y` para `x` e atualiza a contagem de chaves de `x`
    x->keys[i] = y->keys[T_PARAM - 1];
    x->keys_size++;
}

/**
 * @brief Insere uma chave em uma subárvore B cuja raiz `x` não esteja cheia.
 * 
 * @details Se `x` for folha, desloca as chaves maiores para a direita e insere `key` em
 *          ordem crescente. Caso contrário, localiza o filho apropriado para descer; se esse
 *          filho estiver cheio, invoca `btree_split_child()` preventivamente e reavalia em
 *          qual dos dois novos filhos deve prosseguir recursivamente.
 * 
 * @param[in,out] x Ponteiro para o nó raiz (não-cheio) da subárvore alvo.
 * @param[in] key Chave inteira a ser inserida.
 */
void btree_insert_nonfull(Node *x, int key) {
    int i = x->keys_size - 1; // Começa pela última chave válida de `x`

    if (x->isLeaf) {
        // Desloca para a direita todas as chaves maiores que `key`
        while (i >= 0 && key < x->keys[i]) {
            x->keys[i + 1] = x->keys[i];
            i--;
        }

        // Insere `key` na posição ordenada e incrementa a contagem de chaves
        x->keys[i + 1] = key;
        x->keys_size++;
    } else {
        // Encontra o índice do filho onde `key` deve ser inserida
        while (i >= 0 && key < x->keys[i]) {
            i--;
        }
        i++; // `i` agora aponta para o filho `x->childs[i]`

        // Se o filho escolhido estiver cheio, divide-o antes de descer
        if (x->childs[i]->keys_size == 2 * T_PARAM - 1) {
            btree_split_child(x, i);

            // A chave mediana subiu para `x->keys[i]`.
            // Se `key` for maior que essa mediana, devemos descer pelo novo filho à direita (`i + 1`)
            if (key > x->keys[i]) {
                i++;
            }
        }

        // Desce recursivamente para o filho não-cheio
        btree_insert_nonfull(x->childs[i], key);
    }
}

/**
 * @brief Insere uma nova chave em uma Árvore B mantendo todas as suas propriedades.
 * 
 * @details Trata três cenários:
 *          1. Árvore vazia: aloca uma raiz folha e insere a chave;
 *          2. Raiz cheia (`2 * T_PARAM - 1` chaves): aloca uma nova raiz interna, vincula
 *             a raiz antiga como seu primeiro filho, realiza o split e insere a chave;
 *          3. Raiz não-cheia: repassa para `btree_insert_nonfull()`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B onde a chave será inserida.
 * @param[in] key Chave inteira a ser inserida.
 */
void btree_insert(BTree *T, int key) {
    // Caso 1: Árvore vazia, cria a raiz
    if (!T->root) {
        Node *r = node_alloc(true);

        assert(r != NULL); // Verifica se houve falha de alocação de memória

        r->keys[0] = key;
        r->keys_size = 1;

        T->root = r;

        return;
    }

    Node *r = T->root;

    // Caso 2: A raiz está cheia, a árvore precisa crescer um nível para cima
    if (r->keys_size == 2 * T_PARAM - 1) {
        Node *s = node_alloc(false); // a nova raiz é um nó interno

        assert(s != NULL);

        T->root = s;                 // `s` vira a nova raiz da árvore
        s->childs[0] = r;            // A raiz antiga vira o filho 0 de `s`
        r->parent = s;               // Atualiza o ponteiro pai da raiz antiga

        btree_split_child(s, 0);     // Divide a raíz antiga em dois filhos de `s`
        btree_insert_nonfull(s, key); // Insere `key` a partir da nova raiz não-cheia
    } else {
        // Caso 3: A raiz não está cheia, insere diretamente descendo a partir dela
        btree_insert_nonfull(r, key);
    }
}

/**
 * @brief Funde dois filhos adjacentes de um nó interno de uma Árvore B.
 * 
 * @param[in,out] x Ponteiro para o nó pai interno onde ocorrerá a fusão.
 * @param[in] idx Índice da chave separadora em `x->keys` (funde `childs[idx]` com `childs[idx + 1]`).
 */
void btree_merge(Node *x, int idx) {
    Node *child = x->childs[idx]; // Filho à esquerda da chave separadora
    Node *sibling = x->childs[idx + 1]; // Filho à direita da chave separadora
    const int base = child->keys_size; // Em chamadas padrão, `base == T_PARAM - 1`

    // Desce a chave separadora de `x` para o final de `child`
    child->keys[base] = x->keys[idx];

    // Copia todas as chaves de `sibling` para `child` logo após a chave separadora
    for (int i = 0; i < sibling->keys_size; i++) {
        child->keys[base + 1 + i] = sibling->keys[i];
    }

    // Se não forem folhas, transfere também todos os filhos de `sibling` para `child`
    if (!child->isLeaf) {
        for (int i = 0; i <= sibling->keys_size; i++) {
            child->childs[base + 1 + i] = sibling->childs[i];
            if (child->childs[base + 1 + i]) {
                child->childs[base + 1 + i]->parent = child; // Atualiza o pai do filho transferido
            }
        }
    }

    // Atualiza a quantidade total de chaves em `child`
    child->keys_size += sibling->keys_size + 1; // `+1`, pois a chave separadora foi inserida junto

    // Desloca as chaves restantes de `x` uma posição à esquerda para cobrir `idx`
    for (int i = idx + 1; i < x->keys_size; i++) {
        x->keys[i - 1] = x->keys[i];
    }

    // Desloca os ponteiros de filhos de `x` à direita de `sibling` uma posição à esquerda
    for (int i = idx + 2; i <= x->keys_size; i++) {
        x->childs[i - 1] = x->childs[i];
    }

    // Limpa a última posição de filho que ficou ociosa e decrementa o tamanho de `x`
    x->childs[x->keys_size] = NULL;
    x->keys_size--;

    // Desaloca o nó `sibling`, que já teve todo o seu conteúdo transferido para `child`
    node_free(sibling);
}

/**
 * @brief Empresta uma chave do irmão esquerdo para o filho em `idx`.
 * 
 * @param[in,out] x Ponteiro para o nó pai interno.
 * @param[in] idx Índice do filho que receberá a chave emprestada.
 */
void btree_borrow_from_prev(Node *x, int idx) {
    Node *child = x->childs[idx];
    Node *sibling = x->childs[idx - 1];

    // Abre espaço na posição 0 de `child->keys` deslocando suas chaves à direita
    for (int i = child->keys_size - 1; i >= 0; i--) {
        child->keys[i + 1] = child->keys[i];
    }

    // Se `child` não for folha, desloca também seus ponteiros de filhos à direita
    if (!child->isLeaf) {
        for (int i = child->keys_size; i >= 0; i--) {
            child->childs[i + 1] = child->childs[i];
        }
    }

    // A chave separadora do pai desce para o início de `child`
    child->keys[0] = x->keys[idx - 1];

    // O último filho de `sibling` passa a ser o primeiro filho de `child`
    if (!child->isLeaf) {
        child->childs[0] = sibling->childs[sibling->keys_size];
        if (child->childs[0]) {
            child->childs[0]->parent = child;
        }
        sibling->childs[sibling->keys_size] = NULL; // Limpa a referência antiga em `sibling`
    }

    // A maior chave de `sibling` sobe para ocupar o lugar da separadora no pai `x`
    x->keys[idx - 1] = sibling->keys[sibling->keys_size - 1];

    child->keys_size++;
    sibling->keys_size--;
}

/**
 * @brief Empresta uma chave do irmão direito para `x`.
 * 
 * @param[in,out] x Ponteiro para o nó pai interno.
 * @param[in] idx Índice do filho que receberá a chave emprestada.
 */
void btree_borrow_from_next(Node *x, int idx) {
    Node *child = x->childs[idx];
    Node *sibling = x->childs[idx + 1];

    // A chave separadora do pai desce para o final de `child`
    child->keys[child->keys_size] = x->keys[idx];

    // O primeiro filho de `sibling` passa a ser o último filho de `child`
    if (!child->isLeaf) {
        child->childs[child->keys_size + 1] = sibling->childs[0];
        if (child->childs[child->keys_size + 1]) {
            child->childs[child->keys_size + 1]->parent = child;
        }
    }

    // A menor chave de `sibling` sobe para ocupar o lugar da separadora no pai `x`
    x->keys[idx] = sibling->keys[0];

    // Desloca as chaves restantes de `sibling` uma posição à esquerda
    for (int i = 1; i < sibling->keys_size; i++) {
        sibling->keys[i - 1] = sibling->keys[i];
    }

    // Se `sibling` não for folha, desloca seus filhos à esquerda e limpa a última posição
    if (!sibling->isLeaf) {
        for (int i = 1; i <= sibling->keys_size; i++) {
            sibling->childs[i - 1] = sibling->childs[i];
        }
        sibling->childs[sibling->keys_size] = NULL;
    }

    child->keys_size++;
    sibling->keys_size--;
}

/**
 * @brief Garante que o filho em `idx` possua ao menos `T_PARAM` chaves antes da descida.
 * 
 * @details Aplica as regras do Caso 3 de remoção do Cormen:
 *          - Caso 3a (esquerdo): empresta do irmão esquerdo se ele tiver >= `T_PARAM` chaves;
 *          - Caso 3a (direito): empresta do irmão direito se ele tiver >= `T_PARAM` chaves;
 *          - Caso 3b: se nenhum irmão puder emprestar, funde o filho em `idx` com um irmão adjacente
 *            (com o direito, ou com o esquerdo caso `idx` seja o último filho de `x`).
 * 
 * @param[in,out] x Ponteiro para o nó pai interno.
 * @param[in] idx Índice do filho de `x` que está com apenas `T_PARAM - 1` chaves.
 */
void btree_fill_child(Node *x, int idx) {
    if (idx > 0 && x->childs[idx - 1]->keys_size >= T_PARAM) {
        // Caso 3a: irmão esquerdo tem chaves sobrando
        btree_borrow_from_prev(x, idx);
    } else if (idx < x->keys_size && x->childs[idx + 1]->keys_size >= T_PARAM) {
        // Caso 3a: irmão direito tem chaves sobrando
        btree_borrow_from_next(x, idx);
    } else {
        // Caso 3b: ambos os irmãos adjacentes têm apenas `T_PARAM - 1` chaves -> funde
        if (idx < x->keys_size) {
            btree_merge(x, idx);     // Funde `childs[idx]` com o irmão direito
        } else {
            btree_merge(x, idx - 1); // `idx` é o último filho: funde com o irmão esquerdo
        }
    }
}

/**
 * @brief Remove recursivamente uma chave de uma subárvore B seguindo os casos do Cormen.
 * 
 * @details Mantém a invariante de que, ao entrar em qualquer nó `x` (exceto possivelmente a raiz),
 *          `x->keys_size >= T_PARAM`. Trata diretamente:
 *          - Caso 1: chave encontrada em uma folha;
 *          - Caso 2a/2b/2c: chave encontrada em um nó interno (substituição por predecessor,
 *            substituição por sucessor ou fusão dos filhos adjacentes);
 *          - Caso 3a/3b: chave não está em `x`, garantindo via `btree_fill_child()` que o filho
 *            escolhido tenha >= `T_PARAM` chaves antes da chamada recursiva.
 * 
 * @param[in,out] x Ponteiro para o nó raiz da subárvore atual.
 * @param[in] key Chave inteira a ser removida.
 */
void btree_delete_rec(Node *x, int key) {
    // Encontra o primeiro índice `idx` onde `x->keys[idx] >= key`
    int idx = 0;
    while (idx < x->keys_size && x->keys[idx] < key) {
        idx++;
    }

    // --- A chave `key` foi encontrada diretamente no nó `x` ---
    if (idx < x->keys_size && x->keys[idx] == key) {
        if (x->isLeaf) {
            // Caso 1: `x` é folha, remove `x->keys[idx]` deslocando o restante à esquerda
            for (int i = idx + 1; i < x->keys_size; i++) {
                x->keys[i - 1] = x->keys[i];
            }
            x->keys_size--;
        } else {
            // Caso 2: `x` é nó interno
            Node *left_child = x->childs[idx];
            Node *right_child = x->childs[idx + 1];

            if (left_child->keys_size >= T_PARAM) {
                // Caso 2a: filho esquerdo tem >= `T_PARAM` chaves -> substitui pelo predecessor
                int pred = btree_maximum(left_child);
                x->keys[idx] = pred;
                btree_delete_rec(left_child, pred);
            } else if (right_child->keys_size >= T_PARAM) {
                // Caso 2b: filho direito tem >= `T_PARAM` chaves -> substitui pelo sucessor
                int succ = btree_minimum(right_child);
                x->keys[idx] = succ;
                btree_delete_rec(right_child, succ);
            } else {
                // Caso 2c: ambos têm `T_PARAM - 1` chaves -> funde `left_child`, `key` e `right_child`
                btree_merge(x, idx);
                // Agora `key` está dentro de `left_child` (que tem `2 * T_PARAM - 1` chaves)
                btree_delete_rec(left_child, key);
            }
        }
    } else {
        // --- A chave `key` não está em `x` ---
        if (x->isLeaf) {
            // Chegou a uma folha sem encontrar: a chave não existe na árvore
            return;
        }

        // Registra se `key` deve estar na subárvore do último filho de `x`
        bool is_last_child = (idx == x->keys_size);

        // Caso 3: se o filho onde vamos descer só tem `T_PARAM - 1` chaves, reforça-o antes
        if (x->childs[idx]->keys_size < T_PARAM) {
            btree_fill_child(x, idx);
        }

        // Se o último filho foi fundido com o penúltimo, `x->keys_size` diminuiu em 1
        // e o nó fundido agora está em `idx - 1`
        if (is_last_child && idx > x->keys_size) {
            btree_delete_rec(x->childs[idx - 1], key);
        } else {
            btree_delete_rec(x->childs[idx], key);
        }
    }
}

/**
 * @brief Remove uma chave de uma Árvore B mantendo todas as suas propriedades.
 * 
 * @details Delega a remoção para `btree_delete_rec()` e, ao retornar, verifica se a raiz
 *          ficou sem chaves:
 *          - Se a raiz era folha, a árvore ficou vazia;
 *          - Se a raiz era nó interno, seu único filho restante assume como
 *            nova raiz, reduzindo a altura da árvore em 1.
 *          Em ambos os casos, a raiz antiga é desalocada.
 * 
 * @param[in,out] T Ponteiro para a Árvore B onde a chave será removida.
 * @param[in] key Chave inteira a ser removida.
 */
void btree_delete(BTree *T, int key) {
    if (!T || !T->root) {
        return; // Árvore vazia: nada a remover
    }

    btree_delete_rec(T->root, key);

    // Se a raiz ficou vazia após a remoção (por esvaziar a única folha ou por merge dos seus 2 filhos)
    if (T->root->keys_size == 0) {
        Node *old_root = T->root;

        if (old_root->isLeaf) {
            // A última chave da árvore foi removida: árvore volta ao estado vazio (`NULL`)
            T->root = NULL;
        } else {
            // A altura da árvore encolhe em 1: o filho resultante do merge vira a nova raiz
            T->root = old_root->childs[0];
            T->root->parent = NULL;
        }

        node_free(old_root);
    }
}

/**
 * @brief Remove uma chave de uma Árvore B mantendo todas as suas propriedades.
 * 
 * @details Delega a remoção para `btree_delete_rec()` e, ao retornar, verifica se a raiz
 *          ficou sem chaves (`keys_size == 0`):
 *          - Se a raiz era folha, a árvore ficou vazia (`T->root = NULL`);
 *          - Se a raiz era nó interno, seu único filho restante (`childs[0]`) assume como
 *            nova raiz, reduzindo a altura da árvore em 1.
 *          Em ambos os casos, a raiz antiga é desalocada.
 * 
 * @param[in,out] T Ponteiro para a Árvore B onde a chave será removida.
 * @param[in] key Chave inteira a ser removida.
 */
void btree_delete(BTree *T, int key) {
    if (!T || !T->root) {
        return; // Árvore vazia: nada a remover
    }

    btree_delete_rec(T->root, key);

    // Se a raiz ficou vazia após a remoção (por esvaziar a única folha ou por merge dos seus 2 filhos)
    if (T->root->keys_size == 0) {
        Node *old_root = T->root;

        if (old_root->isLeaf) {
            // A última chave da árvore foi removida: árvore volta ao estado vazio (`NULL`)
            T->root = NULL;
        } else {
            // A altura da árvore encolhe em 1: o filho resultante do merge vira a nova raiz
            T->root = old_root->childs[0];
            T->root->parent = NULL;
        }

        node_free(old_root);
    }
}

/**
 * @brief Insere um novo nó em uma árvore BST.
 * 
 * @param[in] T Ponteiro para a árvore BST onde o nó deve ser inserido.
 * @param[in] z Ponteiro para o nó a ser inserido.
 */
void bst_insert(BST *T, Node *z) {
    Node *y = NULL; // `y` vai acompanhar o pai de onde inserir
    Node *x = T->root; // `x` vai rastrear a posição atual durante a busca na árvore

    while (x) {
        y = x; // Guarda o nó atual em `y`
        if (z->key < x->key) {
            // Se a chave é menor, descemos pela subárvore esquerda
            x = x->left;
        } else {
            // Se a chave é maior, descemos pela subárvore direita
            x = x->right;
        }
    }

    z->parent = y; // Define o pai de `z` como `y`

    if (!y) {
        // Se o pai de `z` for nulo, `T` está vazia, então `z` vira a raiz
        T->root = z;
    } else if (z->key < y->key) {
        // Se `z` tiver uma chave menor que a do seu pai, inserimos `z` à esquerda
        y->left = z;
    } else {
        // Se `z` tiver uma chave maior que a do seu pai, inserimos `z` à direita
        y->right = z;
    }
}

/**
 * @brief Remove e desaloca um nó de uma árvore BST.
 * 
 * @param[in] T Ponteiro para a árvore BST onde o nó será removido.
 * @param[in] z Ponteiro para o nó que será removido.
 * 
 * @return Ponteiro para o nó mais profundo da árvore onde o balanceamento
 *         pode ter sido quebrado (caso `T` seja uma AVL).
 */
Node *bst_delete(BST *T, Node *z) {
    Node *fix_node_pin = z->parent; // Serve para rastrear onde o balanceamento possivelmente mudará (caso `T` seja uma AVL)
    
    if (z->left == NULL) {
        // Não tem subárvore à esquerda, então colocamos a subárvore direta no lugar de `z`
        transplant(T, z, z->right);
    } else if (z->right == NULL) {
        // Não tem subárvore à direita, então colocamos a subárvore esquerda no lugar de `z`
        transplant(T, z, z->left);
    } else { // Tem duas subárvores, então colocaremos o sucessor em-ordem de `z` no lugar dele
        Node *y = bst_successor(z); // Menor elemento da subárvore direita de `z`

        if (y->parent != z) {
            fix_node_pin = y->parent; // Se o sucessor não é filho direto, o rebalanceamento começa no pai do sucessor
            transplant(T, y, y->right);
            y->right = z->right;
            y->right->parent = y;
        } else {
            fix_node_pin = y; // Se o sucessor era filho direto, o rebalanceamento começa no sucessor
        }

        transplant(T, z, y);
        y->left = z->left;
        y->left->parent = y;
    }

    node_free(z);

    return fix_node_pin;
}

/**
 * @brief Calcula recursivamente o tamanho (quantidade de nós) de uma subárvore BST.
 * 
 * @param[in] x Ponteiro para a raíz da subárvore BST a ser calculada.
 * 
 * @return Inteiro positivo representando a quantidade de nós existentes na subárvore BST fornecida.
 */
int bst_size(Node *x) {
    if (!x) // Se `x` for nulo, a subárvore está vazia
        return 0;
    else // Conta recursivamente o tamanho atual com o da direita e da esquerda
        return 1 + bst_size(x->left) + bst_size(x->right);
}

/**
 * @brief Imprime recursivamente uma representação textual de uma subárvore BST.
 * 
 * @param[in] n Nó raiz da subárvore a ser impressa.
 */
void bst_printRec(Node *n) {
    if (n) {
        bst_printRec(n->left);
        printf("%02d ", n->key);
        bst_printRec(n->right);
    }
}

/**
 * @brief Imprime recursivamente uma representação textual de uma árvore BST.
 * 
 * @param[in] T Ponteiro para a BST a ser impressa.
 */
void bst_print(BST *T) {
    printf("BST: [ ");
    bst_printRec(T->root);
    printf("]\n");
}

/**
 * @brief Percorre uma subárvore BST em-ordem e armazena suas chaves em um vetor.
 * 
 * @param[in] nd Ponteiro para o nó raiz da subárvore a ser percorrida.
 * @param[out] arr Ponteiro para um vetor (já alocado) onde as chaves serão armazenadas.
 * 
 * @param[in,out] index Ponteiro para a variável inteira que controla a posição atual no vetor. 
 *                      Deve apontar para um valor inicial de `0` na primeira chamada.
 */
void bst_store(Node *nd, int *arr, int *index) {
    if (nd) {
        bst_store(nd->left, arr, index); 
        arr[(*index)++] = nd->key; // Armazena a chave do nó atual e incrementa o índice "compartilhado" do arranjo
        bst_store(nd->right, arr, index);
    }
}

/**
 * @brief Função de comparação para ordenação crescente de inteiros.
 * 
 * @details Converte os ponteiros genéricos (void *) para ponteiros de inteiros (int *) e 
 *          subtrai os valores apontados para determinar a ordem relativa entre eles.
 * 
 * @param[in] a Ponteiro genérico para o primeiro elemento a ser comparado.
 * @param[in] b Ponteiro genérico para o segundo elemento a ser comparado.
 * 
 * @return O resultado da comparação.
 * 
 * @retval - `-1`: Se `a` for menor que `b`;
 * @retval - `0`: Se `a` for igual a `b`;
 * @retval - `1`: Se `a` for maior que `b`.
 * 
 * Pode ser utilizado como "`int_comp(a, b)` `op` `0`"
 *          (onde `op` é o operador de comparação desejado).
 * 
 *          Ex:
 *
 *              - "`int_comp(a, b)` `<` `0`" - Testa se `a < b`;
 * 
 *              - "`int_comp(a, b)` `>=` `0`" - Testa se `a >= b`;
 */
int int_comp(const void *a, const void *b) {
    const int val_a = *(const int *)a; // Faz o "cast" pra "int *" e armazena o valor apontado por `a`
    const int val_b = *(const int *)b; // Faz o "cast" pra "int *" e armazena o valor apontado por `b`

    if (val_a < val_b) {
        return -1;
    } else if (val_a > val_b) {
        return 1;
    } else {
        return 0;
    }
}

/**
 * @brief Verifica se uma subárvore BST possui exatamente as mesmas chaves
 *        (considerando-se um percurso em-ordem) de um vetor de referência.
 * 
 * @details A validação se inicia comparando o tamanho da árvore com o do vetor.
 *          Após isso, o vetor de referência é copiado e ordenado.
 *          Por fim, extrai as chaves da árvore (também em-ordem)
 *          e realiza uma comparação elemento a elemento.
 * 
 * @param[in] nd Ponteiro para o nó raiz da subárvore BST a ser verificada.
 * @param[in] data Ponteiro constante para um vetor contendo as chaves de referência.
 * @param[in] N Quantidade de elementos contidos no vetor de referência.
 * 
 * @return Resultado da validação da subárvore.
 * 
 * @retval - `true`: se a subárvore contiver exatamente as mesmas chaves em-ordem do vetor;
 * @retval - `false`: caso o tamanho da subárvore seja diferente ou alguma
 *           chave não corresponda ao seu respectivo valor de referência.
 */
bool bst_check(Node *nd, const int *const data, const int N) {
    const int tsize = bst_size(nd); // Quantos nós a subárvore tem

    if (tsize != N) { // Se a quantidade é diferente, não podem ser iguais
        return false;
    }
    if (N == 0) { // Se ambos forem vazios, são iguais
        return true;
    }

    int *arr = (int *) malloc(sizeof(int) * N);
    memcpy(arr, data, sizeof(int) * N); // Cria uma cópia do arranjo `data` no arranjo `arr`
    qsort(arr, N, sizeof(int), int_comp); // Ordena `arr`

    int *tarr = (int *) malloc(sizeof(int) * tsize); // Arranjo para as chaves da árvore 
    int index = 0; // `bst_store()` requer um índice inicial `0`
    bst_store(nd, tarr, &index); // Armazena as chaves em-ordem da subárvore em `tarr`

    // for (int i = 0; i < N; i++)
    //    printf("(%02d ; %02d)\n", arr[i], tarr[i]);
    // fflush(stdout);

    bool match = true; // Assume que já estão ordenados e percorre procurando algum valor que não seja igual
    for (int i = 0; i < N && match; i++) {
        if (arr[i] != tarr[i]) {
            match = false;
        }
    }

    // Desaloca os arranjos auxiliares
    free(tarr);
    free(arr);

    return match;
}

/**
 * @brief Imprime uma representação textual da estrutura geometrica completa de uma subárvore BST deitada no terminal.
 * 
 * @details Utiliza um percurso invertido (Direita->Raiz->Esquerda) e uma identação progressiva
 *          para desenhar a árvore "deitada". A raiz aparece na margem esquerda do terminal,
 *          a subárvore direita cresce para a parte de cima e a esquerda para a parte de baixo.
 * 
 * @param[in] root Ponteiro para o nó raiz da subárvore a ser impressa.
 * @param[in] space Quantidade atual de espaços (identação) para o nível de profundidade atual.
 */
void bst_printTreeRec(Node *root, int space) {
    if (root) {
        space += TAB_SIZE;

        bst_printTreeRec(root->right, space);

        printf("\n");
        for (int i = TAB_SIZE; i < space; i++) {
            printf(" ");
        }
        printf("%02d\n", root->key);

        bst_printTreeRec(root->left, space);
    }
}

/**
 * @brief Imprime uma representação textual da estrutura geometrica completa de uma árvore BST deitada no terminal.
 * 
 * @param[in] T Ponteiro para a árvore BST a ser representada.
 */
void bst_printTree(BST *T) {
    bst_printTreeRec(T->root, 0);
}


/*------------------------------------------------------------------------------
 * Permutação de um Arranjo
 *
 * Implementan o algoritmo iterativo de Narayana Pandita para a permutação de
 * um arranjo em ordem lexicográfica.
 */

/**
 * @brief Troca o valor de duas variáveis inteiras.
 * 
 * @param[in] a Ponteiro para a primeira variável inteira a ser permutada.
 * @param[in] b Ponteiro para a segunda variável inteira a ser permutada.
 */
void swap(int *a, int *b) {
    const int temp = *a;
    *a = *b;
    *b = temp;
}

/**
 * @brief Inverte a ordem dos elementos de um sub-arranjo (uma parte) específico dentro de um vetor.
 * 
 * @details Utiliza dois índices que convergem para o centro do sub-arranjo. A cada iteração,
 *          os elementos das extremidades opostas são trocados utilizando a função `swap()`.
 * 
 * @param[in,out] arr Ponteiro para o vetor contendo o sub-arranjo a ser invertido
 *                    (a alteração é feita no próprio vetor original).
 * @param[in] inicio Índice inicial (inclusivo) do sub-arranjo onde a inversão começará.
 * @param[in] fim Índice final (inclusivo) do sub-arranjo onde a inversão terminará.
 */
void perm_invert(int *arr, int inicio, int fim) {
    while (inicio < fim) {
        swap(&arr[inicio], &arr[fim]);
        inicio++;
        fim--;
    }
}

/**
 * @brief Gera a próxima permutação lexicográfica de um arranjo.
 * 
 * @details Implementa o algoritmo de Narayana Pandita. O algoritmo 
 *          se inicia encontrando o maior índice `i` tal que `arr[i] < arr[i+1]`; 
 *          Depois, encontra o maior índice `j` > `i` onde `arr[j] > arr[i]`;
 *          Posteriormente, troca os elementos de `i` e `j` usando `swap()`;
 *          Por fim, inverte a ordem do sufixo a partir de `i+1` usando `perm_invert()`.
 *          Se o arranjo estiver em ordem decrescente (a última permutação
 *          possível), a função retorna false.
 * 
 * @param[in,out] arr Ponteiro para o arranjo de inteiros que será permutado.
 * @param[in] tamanho Quantidade de elementos contidos no arranjo.
 * 
 * @return Status da geração da nova permutação.
 * 
 * @retval - `true`: se uma nova permutação foi gerada com sucesso;
 * @retval - `false`: se não houver mais permutações possíveis (o arranjo 
 *         chegou à sua ordem reversa máxima).
 */
bool perm_next(int *arr, int tamanho) {
    int i = tamanho - 2;

    while (i >= 0 && arr[i] >= arr[i + 1]) {
        i--;
    }

    if (i < 0) {
        return false;
    }

    int j = tamanho - 1;
    while (arr[j] <= arr[i]) {
        j--;
    }

    swap(&arr[i], &arr[j]);

    perm_invert(arr, i + 1, tamanho - 1);

    return true;
}


/*------------------------------------------------------------------------------
 * Funções Auxiliares
 */

/**
 * @brief Imprime uma representação textual de um arranjo de inteiros ("data").
 * 
 * @param[in] data Ponteiro para o arranjo a ser impresso.
 * @param[in] N Quantidade de elementos contidos no arranjo `data`.
 */
void data_print(const int *const data, const int N) {
    printf("data: [ ");
    for (int i = 0; i < N; i++) {
        printf("%02d ", data[i]);
    }
    printf("]\n");
}

/**
 * @brief Remove todas as ocorrências de um valor específico em um arranjo.
 * 
 * @details A remoção é feita sobrescrevendo o elemento alvo e deslocando todos os 
 *          elementos subsequentes uma posição para a esquerda. O índice do loop é 
 *          decrementado (i--) após uma remoção para que valores adjacentes idênticos 
 *          não sejam ignorados após um deslocamento.
 * 
 * @param[in,out] arr Ponteiro para o arranjo onde a remoção ocorrerá.
 * @param[in] N Tamanho atual do arranjo.
 * @param[in] value O valor numérico que será procurado e removido do arranjo.
 * 
 * @return O novo tamanho do arranjo (`N` - a quantidade de elementos removidos).
 */
int arr_remove(int *arr, int N, int value) {
    for (int i = 0; i < N; i++) {
        if (arr[i] == value) {
            for (int j = i; j < N - 1; j++) {
                arr[j] = arr[j + 1];
            }

            N--;
            i--;
        }
    }

    return N;
}

/**
 * @brief Verifica recursivamente se todos os nós de uma subárvore respeitam as propriedades BST.
 * 
 * @param[in] n Ponteiro para o nó raiz da subárvore a ser validada.
 * @param[in] min_node Ponteiro para o nó que servirá como limite inferior exclusivo (ou `NULL` se não houver limite).
 * @param[in] max_node Ponteiro para o nó que servirá como limite superior exclusivo (ou `NULL` se não houver limite).
 * 
 * @return Resultado da validação da subárvore.
 * 
 * @retval - `true`: Se todos os nós estiverem dentro dos limites permitidos;
 * @retval - `false`: Caso algum nó seja encontrado fora dos limites permitidos.
 */
bool valid_bst(Node *n, Node *min_node, Node *max_node) {
    if (!n) return true; // Uma subárvore vazia (`NULL`) já é uma BST válida

    // A chave do nó atual deve ser maior que a do limite inferior
    if (min_node && n->key <= min_node->key) return false;
    
    // A chave do nó atual deve ser menor que a do limite superior
    if (max_node && n->key >= max_node->key) return false;

    // Ao descer pela esquerda: o teto passa a ser o nó atual, o mínimo continua o mesmo
    // Ao descer pela direita: o piso passa a ser o nó atual, o máximo continua o mesmo
    return valid_bst(n->left, min_node, n) && valid_bst(n->right, n, max_node);
}

/**
 * @brief Valida estruturalmente se uma subárvore obedece a todas as
 *        propriedades de uma árvore AVL.
 * 
 * @param[in] n Ponteiro para o nó raiz da subárvore a ser validada.
 * 
 * @return Resultado da validação da subárvore.
 * 
 * @retval - `true`: Se for uma AVL perfeitamente válida;
 * @retval - `false`: Caso alguma propriedade seja violada.
 */
// bool valid_avl(Node *n) {
//     if (!n) return true; // Uma subárvore vazia é uma AVL válida

//     // Valida se a altura armazenada no nó atual condiz com a sua altura real
//     if (n->height != compute_real_height(n)) return false;

//     // Valida se o balanceamento retornado no nó atual condiz com o seu balanceamento real
//     int balance = get_balance(n);
//     if (balance != compute_real_height(n->left) - compute_real_height(n->right)) {
//         return false;
//     }

//     // Valida o fator de balanceamento
//     if (balance < -ALLOWED_IMBALANCE || balance > ALLOWED_IMBALANCE) {
//         return false; // O nó está desbalanceado, então não é uma AVL válida
//     }

//     // Valida se os ponteiros estão corretamente bidirecionais
//     if (n->left && n->left->parent != n) {
//         return false;
//     }
//     if (n->right && n->right->parent != n) {
//         return false;
//     }

//     // Valida a propriedade BST (menores à esquerda e maiores à direita)
//     if (!valid_bst(n, NULL, NULL)) return false;

//     // Continua a validação descendo recursivamente para todos os nós descendentes
//     return valid_avl(n->left) && valid_avl(n->right);
// }

/**
 * @brief Valida exaustivamente uma estrutura AVL testando todas as permutações 
 *        possíveis de inserções e remoções para um determinado conjunto de entrada.
 * 
 * @param[in] data_base Arranjo contendo o conjunto de chaves para os testes (deve estar ordenado!).
 * @param[in] N Tamanho do arranjo `data_base`.
 * @param[out] tested_count Ponteiro para armazenar o total de permutações testadas com sucesso.
 * 
 * @return Código de retorno do resultado da validação.
 * 
 * @retval - `0`: Se a árvore permanecer válida em 100% dos cenários de teste;
 * @retval - `1`: Falha na alocação de memória para os arranjos auxiliares na heap;
 * @retval - `2`: Falha na alocação de memória para a raiz da árvore (`bst_alloc`);
 * @retval - `3`: Inconsistência de dados - `bst_check` falhou após uma INSERÇÃO;
 * @retval - `4`: Estrutura inválida - `valid_avl` falhou após uma INSERÇÃO;
 * @retval - `5`: Inconsistência de dados - `bst_check` falhou após uma REMOÇÃO;
 * @retval - `6`: Estrutura inválida - `valid_avl` falhou após uma REMOÇÃO.
 */
// int brute_force_avl_validation(const int *data_base, const int N, unsigned long long *tested_count) {
//     int status = 0; // Inicializado com "Sucesso"

//     int *data_insert = (int *) malloc(sizeof(int) * N);
//     int *data_remove = (int *) malloc(sizeof(int) * N);
//     int *arr = (int *) malloc(sizeof(int) * N);

//     if (!data_insert || !data_remove || !arr) {
//         status = 1;
//         goto cleanup;
//     }

//     memcpy(data_insert, data_base, sizeof(int) * N);
//     *tested_count = 0; // O número de permutações validadas com sucesso

//     do { // Loop de Inserção
//         memcpy(data_remove, data_base, sizeof(int) * N);

//         do { // Loop de Remoção
//             BST *T = bst_alloc();
//             if (!T) {
//                 status = 2; // Falhou ao alocar a árvore
//                 goto cleanup;
//             }

//             // Teste de Inserções
//             for (int i = 0; i < N; i++) {
//                 Node *nd = node_alloc(data_insert[i]);
//                 avl_insert(T, nd);

//                 if (!bst_check(T->root, data_insert, i + 1)) {
//                     bst_free(T);
//                     status = 3; // Dados inconsistentes
//                     goto cleanup;
//                 }
                
//                 if (!valid_avl(T->root)) {
//                     bst_free(T);
//                     status = 4; // Estrutura AVL inválida
//                     goto cleanup;
//                 }
//             }
            
//             int asize = N;
//             memcpy(arr, data_insert, sizeof(int) * asize);
            
//             // Teste de Remoções
//             for (int i = 0; i < N; i++) {
//                 avl_delete(T, bst_search(T->root, data_remove[i]));
//                 asize = arr_remove(arr, asize, data_remove[i]);
                
//                 if (!bst_check(T->root, arr, asize)) {
//                     bst_free(T);
//                     status = 5; // Dados inconsistentes
//                     goto cleanup;
//                 }
                
//                 if (!valid_avl(T->root)) {
//                     bst_free(T);
//                     status = 6; // Estrutura AVL inválida
//                     goto cleanup;
//                 }
//             }

//             bst_free(T);
//             (*tested_count)++;

//         } while (perm_next(data_remove, N));
//     } while (perm_next(data_insert, N));

// cleanup:
//     // Esse bloco será executado tanto em sucesso quanto em falha
//     if (data_remove) free(data_remove);
//     if (data_insert) free(data_insert);
//     if (arr) free(arr);
    
//     return status;
// }

int main() {
    int DATA_BASE[] = {1, 2, 3, 4, 5};
    const int N = sizeof(DATA_BASE) / sizeof(int); // Tamanho do arranjo `DATA_BASE`

    // Garante que o arranjo base está na menor permutação lexicográfica possível (ordenado em ordem crescente)
    qsort(DATA_BASE, N, sizeof(int), int_comp); 

    unsigned long long permutacoesTestadas = 0ULL;

    // printf("\nIniciando bateria de testes AVL...\n");

    // int status = brute_force_avl_validation(DATA_BASE, N, &permutacoesTestadas);

    // if (status == 0) {
    //     printf("\n%llu permutações distintas de inserções e remoções foram validadas com sucesso!\n", permutacoesTestadas);
    //     return EXIT_SUCCESS;
    // } else {
    //     printf("\nErro: Testes abortados prematuramente.\n");
    //     printf("(Número de permutações bem sucedidas antes da falha: %llu)\n", permutacoesTestadas);
    //     printf("Detalhamento do erro: ");

    //     switch (status) {
    //         case 1:
    //             printf("Código [1]: Falha de alocação de memória (arranjos auxiliares).\n");
    //             break;
    //         case 2:
    //             printf("Código [2]: Falha de alocação de memória (\"bst_alloc\").\n");
    //             break;
    //         case 3:
    //             printf("Código [3]: Inconsistência nos dados (\"bst_check\" falhou) após uma inserção.\n");
    //             break;
    //         case 4:
    //             printf("Código [4]: Estrutura inválida (\"valid_avl\" falhou) após uma inserção.\n");
    //             break;
    //         case 5:
    //             printf("Código [5]: Inconsistência nos dados (\"bst_check\" falhou) após uma remoção.\n");
    //             break;
    //         case 6:
    //             printf("Código [6]: Estrutura inválida (\"valid_avl\" falhou) após uma remoção.\n");
    //             break;
    //         default:
    //             printf("Código [?]: Erro desconhecido.\n");
    //             break;
    //     }

    //     printf("\n");
    //     return EXIT_FAILURE;
    // }
}
