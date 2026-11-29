#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#define T_PARAM 2 // O parâmetro `T` da árvore B (define o máximo e mínimo de chaves em um nó e deve ser >= 2)

#define TAB_SIZE 4          // Quantos espaços devem ser utilizados para representar um "TAB" no terminal

// #define SHOW_STEPS       // A existência dessa diretiva controla a impressão detalhada dos testes

// Nome do arquivo onde os nós serão salvos no disco
#define BTREE_FILENAME "btree.data"

// Referência para um nó nulo no disco
#define DISK_NULL (-1L)

#if T_PARAM < 2
    #error "T_PARAM deve ser maior ou igual a 2!"
#endif

// Serve como um "ponteiro" para nós salvos no disco
typedef long DiskOffset;

typedef struct BTreeHeader {
    int t_param;               // Grau mínimo `T_PARAM` gravado no arquivo
    DiskOffset root_offset;    // Offset da raiz em `BTREE_FILENAME` (ou `DISK_NULL` se vazia)
    DiskOffset free_list_head; // Cabeça da lista encadeada de blocos livres no arquivo (ou `DISK_NULL`)
} BTreeHeader;

typedef struct Node {
    DiskOffset self_offset;        // Deslocamento (em bytes) deste nó no arquivo em disco
    int keys[2*T_PARAM-1];         // Arranjo de chaves presentes nesse nó
    int keys_size;                 // Quantas chaves existem no arranjo de chaves desse nó
    DiskOffset parent;             // Offset do nó pai desse nó (ou `DISK_NULL`)
    DiskOffset childs[2*T_PARAM];  // Arranjo de offsets para os filhos desse nó
    bool isLeaf;                   // Rastreia se esse nó é uma folha
} Node;

typedef struct BTree {
    FILE *fp;                       // Ponteiro para o arquivo binário em disco
    BTreeHeader header;             // Cabeçalho em sincronia com o byte 0 do arquivo
    unsigned long long disk_reads;  // Contador de operações `disk_read`
    unsigned long long disk_writes; // Contador de operações `disk_write`
} BTree;

typedef struct BTreeSearchResult {
    DiskOffset node_offset; // Offset do nó onde a chave foi encontrada (ou `DISK_NULL`)
    int index;              // Índice da chave no arranjo de chaves do nó (ou `-1`, se não encontrada)
} BTreeSearchResult;

/**
 * @brief Grava o cabeçalho (`BTreeHeader`) da Árvore B no início do arquivo em disco.
 * 
 * @details Posiciona o cursor no byte `0` (`SEEK_SET`) de `T->fp` e persiste o estado atual
 *          de `T->header` (`t_param`, `root_offset` e `free_list_head`) em `BTREE_FILENAME`.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B com arquivo aberto em `T->fp`.
 */
void disk_header_write(BTree *T) {
    assert(T && T->fp);
    int seek_ok = fseek(T->fp, 0L, SEEK_SET);
    assert(seek_ok == 0);
    size_t written = fwrite(&T->header, sizeof(BTreeHeader), 1, T->fp);
    assert(written == 1);
}

/**
 * @brief Lê o cabeçalho (`BTreeHeader`) da Árvore B a partir do início do arquivo em disco.
 * 
 * @details Posiciona o cursor no byte `0` (`SEEK_SET`) de `T->fp` e carrega os metadados
 *          gravados no arquivo para `T->header`.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B onde `T->header` será preenchido.
 */
void disk_header_read(BTree *T) {
    assert(T && T->fp);
    int seek_ok = fseek(T->fp, 0L, SEEK_SET);
    assert(seek_ok == 0);
    size_t read_ok = fread(&T->header, sizeof(BTreeHeader), 1, T->fp);
    assert(read_ok == 1);
}

/**
 * @brief Carrega um nó da Árvore B do arquivo em disco para a memória RAM.
 * 
 * @details Posiciona o cursor em `offset`, lê exatamente `sizeof(Node)` bytes
 *          para `out_node` e incrementa o contador `T->disk_reads`.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B com arquivo aberto em `T->fp`.
 * @param[in] offset Deslocamento em bytes do nó no arquivo (deve ser diferente de `DISK_NULL`).
 * @param[out] out_node Ponteiro para a estrutura `Node` em RAM onde os dados lidos serão gravados.
 */
void disk_read(BTree *T, DiskOffset offset, Node *out_node) {
    assert(T && T->fp && out_node && offset != DISK_NULL);
    int seek_ok = fseek(T->fp, offset, SEEK_SET);
    assert(seek_ok == 0);
    size_t read_ok = fread(out_node, sizeof(Node), 1, T->fp);
    assert(read_ok == 1);
    T->disk_reads++;
}

/**
 * @brief Persiste um nó da Árvore B da memória RAM para o arquivo em disco.
 * 
 * @details Posiciona o cursor em `node->self_offset`, grava `sizeof(Node)` bytes
 *          no arquivo e incrementa o contador `T->disk_writes`.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B com arquivo aberto em `T->fp`.
 * @param[in] node Ponteiro constante para o nó a ser salvo (com `self_offset != DISK_NULL`).
 */
void disk_write(BTree *T, const Node *node) {
    assert(T && T->fp && node && node->self_offset != DISK_NULL);
    int seek_ok = fseek(T->fp, node->self_offset, SEEK_SET);
    assert(seek_ok == 0);
    size_t written = fwrite(node, sizeof(Node), 1, T->fp);
    assert(written == 1);
    T->disk_writes++;
}

/**
 * @brief Aloca um novo bloco de nó no arquivo em disco e o inicializa em RAM.
 * 
 * @details Reutiliza o primeiro bloco disponível da free-list (`T->header.free_list_head`),
 *          ou expande o arquivo em `SEEK_END` caso a free-list esteja vazia. Inicializa todos
 *          os campos do nó (zerando padding com `memset`, definindo `self_offset`, `isLeaf`,
 *          `parent = DISK_NULL` e todos os `childs[i] = DISK_NULL`) e grava o bloco no disco
 *          imediatamente para reservar fisicamente o espaço no arquivo.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B com arquivo aberto em `T->fp`.
 * @param[in] isLeaf Valor booleano definindo se o novo nó nasce como folha ou nó interno.
 * @param[out] out_node Ponteiro para a estrutura `Node` em RAM que receberá o nó recém-alocado.
 */
void disk_alloc_node(BTree *T, bool isLeaf, Node *out_node) {
    assert(T && T->fp && out_node);
    DiskOffset new_offset;

    if (T->header.free_list_head != DISK_NULL) {
        // Reutiliza o primeiro bloco livre da free-list
        new_offset = T->header.free_list_head;
        Node free_slot;
        disk_read(T, new_offset, &free_slot);
        T->header.free_list_head = free_slot.parent; // `parent` guarda o próximo da free-list
        disk_header_write(T);
    } else {
        // Aloca um novo bloco no final do arquivo
        int seek_ok = fseek(T->fp, 0L, SEEK_END);
        assert(seek_ok == 0);
        new_offset = ftell(T->fp);
        assert(new_offset >= (long)sizeof(BTreeHeader));
    }

    // Zera a struct inteira
    memset(out_node, 0, sizeof(Node));
    
    out_node->self_offset = new_offset;
    out_node->isLeaf = isLeaf;
    out_node->keys_size = 0;
    out_node->parent = DISK_NULL;

    for (int i = 0; i < 2 * T_PARAM; i++) {
        out_node->childs[i] = DISK_NULL;
    }

    // Escreve no disco para reservar fisicamente o espaço no arquivo
    disk_write(T, out_node);
}

/**
 * @brief Libera um bloco de nó no arquivo em disco, devolvendo-o para a free-list.
 * 
 * @details Sobrescreve o bloco em `offset` encadeando-o na cabeça da lista de blocos livres
 *          (armazenando o antigo `free_list_head` no campo `parent`), atualiza
 *          `T->header.free_list_head = offset` e persiste o cabeçalho no disco.
 * 
 * @param[in,out] T Ponteiro não-nulo para a Árvore B com arquivo aberto em `T->fp`.
 * @param[in] offset Deslocamento em bytes do nó a ser liberado (deve ser diferente de `DISK_NULL`).
 */
void disk_free_node(BTree *T, DiskOffset offset) {
    assert(T && T->fp && offset != DISK_NULL);

    Node dead_node;
    memset(&dead_node, 0, sizeof(Node));
    dead_node.self_offset = offset;
    dead_node.parent = T->header.free_list_head; // Encadeia na cabeça da free-list
    disk_write(T, &dead_node);

    T->header.free_list_head = offset;
    disk_header_write(T);
}

/**
 * @brief Cria uma nova Árvore B vazia persistida em arquivo binário no disco.
 * 
 * @details Aloca a estrutura `BTree`, cria/trunca `filename` em modo `"w+b"`,
 *          inicializa o cabeçalho com `T_PARAM`, `root_offset = DISK_NULL` e
 *          `free_list_head = DISK_NULL`, e grava o cabeçalho no byte `0`.
 * 
 * @param[in] filename Caminho do arquivo binário em disco.
 * 
 * @return Ponteiro para a Árvore B criada, ou `NULL` em caso de falha.
 */
BTree *btree_create(const char *filename) {
    BTree *T = (BTree *) calloc(1, sizeof(BTree));
    if (!T) {
        return NULL;
    }

    T->fp = fopen(filename, "w+b");
    if (!T->fp) {
        free(T);
        return NULL;
    }

    T->header.t_param = T_PARAM;
    T->header.root_offset = DISK_NULL;
    T->header.free_list_head = DISK_NULL;
    disk_header_write(T);

    return T;
}

/**
 * @brief Abre uma Árvore B previamente gravada em arquivo binário no disco.
 * 
 * @details Aloca a estrutura `BTree`, abre `filename` em modo `"r+b"`,
 *          carrega o cabeçalho gravado no byte `0` e valida `t_param == T_PARAM`.
 * 
 * @param[in] filename Caminho do arquivo binário em disco.
 * 
 * @return Ponteiro para a Árvore B aberta, ou `NULL` em caso de falha.
 */
BTree *btree_open(const char *filename) {
    BTree *T = (BTree *) calloc(1, sizeof(BTree));
    if (!T) {
        return NULL;
    }

    T->fp = fopen(filename, "r+b");
    if (!T->fp) {
        free(T);
        return NULL;
    }

    disk_header_read(T);
    assert(T->header.t_param == T_PARAM);

    return T;
}

/**
 * @brief Persiste o cabeçalho, fecha o arquivo em disco e desaloca a estrutura `BTree` em RAM.
 * 
 * @param[in] T Ponteiro para a Árvore B a ser fechada.
 */
void btree_close(BTree *T) {
    if (!T) {
        return;
    }

    if (T->fp) {
        disk_header_write(T);
        fclose(T->fp);
    }

    free(T);
}

/**
 * @brief Busca e retorna a menor chave contida em uma subárvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] x_off Offset do nó raiz da subárvore alvo (diferente de `DISK_NULL`).
 * 
 * @returns A menor chave inteira encontrada na subárvore.
 */
int btree_minimum(BTree *T, DiskOffset x_off) {
    Node x;
    disk_read(T, x_off, &x);

    // Desce sempre pelo filho mais à esquerda até alcançar uma folha
    while (!x.isLeaf) {
        disk_read(T, x.childs[0], &x);
    }

    return x.keys[0]; // Retorna a primeira chave do nó (a menor)
}

/**
 * @brief Busca e retorna a maior chave contida em uma subárvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] x_off Offset do nó raiz da subárvore alvo (diferente de `DISK_NULL`).
 * 
 * @returns A maior chave inteira encontrada na subárvore.
 */
int btree_maximum(BTree *T, DiskOffset x_off) {
    Node x;
    disk_read(T, x_off, &x);

    // Desce sempre pelo filho mais à direita até alcançar uma folha
    while (!x.isLeaf) {
        disk_read(T, x.childs[x.keys_size], &x);
    }

    return x.keys[x.keys_size - 1]; // Retorna a última chave do nó (a maior)
}

/**
 * @brief Busca por uma chave em uma subárvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] x_off Offset do nó raiz da subárvore onde a busca será realizada.
 * @param[in] key Chave a ser buscada.
 * 
 * @return Estrutura `BTreeSearchResult` contendo `{offset_do_nó, índice}` se encontrada,
 *         ou `{DISK_NULL, -1}` caso contrário.
 */
BTreeSearchResult btree_search(BTree *T, DiskOffset x_off, int key) {
    while (x_off != DISK_NULL) {
        Node x;
        disk_read(T, x_off, &x);

        int i = 0;

        // Encontra a primeira chave em `x` que seja >= `key`
        while (i < x.keys_size && key > x.keys[i]) {
            i++;
        }

        // Verifica se encontrou a chave exatamente na posição `i`
        if (i < x.keys_size && key == x.keys[i]) {
            return (BTreeSearchResult){ x.self_offset, i };
        }

        // Se chegou em uma folha e não encontrou, a chave não está na árvore
        if (x.isLeaf) {
            return (BTreeSearchResult){ DISK_NULL, -1 };
        }

        // Desce para o filho correspondente ao intervalo da chave
        x_off = x.childs[i];
    }

    return (BTreeSearchResult){ DISK_NULL, -1 };
}

/**
 * @brief Divide um filho cheio de um nó interno de uma Árvore B em dois nós.
 * 
 * @details Recebe um nó interno não-cheio `x` e o índice `i` de um filho `y = x->childs[i]`
 *          que está cheio (`2 * T_PARAM - 1` chaves). Aloca um novo nó `z` no disco para receber a
 *          metade superior das chaves (e filhos, se `y` não for folha), promove a chave
 *          mediana de `y` para a posição `i` de `x` e encaixa `z` como filho `i + 1` de `x`.
 *          Mantém a integridade dos offsets `parent` em todos os nós afetados e persiste
 *          `y`, `z` e `x` no disco.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó pai em RAM (não-cheio) onde a chave mediana será inserida.
 * @param[in] i Índice do filho cheio em `x->childs` que será dividido.
 */
void btree_split_child(BTree *T, Node *x, int i) {
    Node y;
    disk_read(T, x->childs[i], &y); // Filho cheio que será dividido

    Node z;
    disk_alloc_node(T, y.isLeaf, &z); // Novo nó no disco que receberá a metade direita de `y`

    z.parent = x->self_offset;  // O novo nó `z` também é filho de `x`
    z.keys_size = T_PARAM - 1;  // `z` receberá `T_PARAM - 1` chaves

    // Copia as `T_PARAM - 1` maiores chaves de `y` para `z`
    // (índices `T_PARAM` até `2 * T_PARAM - 2` de `y`)
    for (int j = 0; j < T_PARAM - 1; j++) {
        z.keys[j] = y.keys[j + T_PARAM];
    }

    // Se `y` não for folha, transfere também os `T_PARAM` últimos filhos de `y` para `z`
    if (!y.isLeaf) {
        for (int j = 0; j < T_PARAM; j++) {
            z.childs[j] = y.childs[j + T_PARAM];

            if (z.childs[j] != DISK_NULL) {
                Node moved;
                disk_read(T, z.childs[j], &moved);
                moved.parent = z.self_offset; // Atualiza o pai do filho transferido
                disk_write(T, &moved);
            }

            y.childs[j + T_PARAM] = DISK_NULL; // Limpa a referência antiga em `y`
        }
    }

    // Reduz o tamanho de `y` para manter apenas as `T_PARAM - 1` menores chaves
    // (a chave mediana fica em `y.keys[T_PARAM - 1]`)
    y.keys_size = T_PARAM - 1;

    // Desloca os filhos de `x` à direita de `i` uma posição para abrir espaço para `z`
    for (int j = x->keys_size; j >= i + 1; j--) {
        x->childs[j + 1] = x->childs[j];
    }

    x->childs[i + 1] = z.self_offset;

    // Desloca as chaves de `x` a partir de `i` uma posição à direita para receber a mediana
    for (int j = x->keys_size - 1; j >= i; j--) {
        x->keys[j + 1] = x->keys[j];
    }

    // Promove a chave mediana de `y` para `x` e atualiza a contagem de chaves de `x`
    x->keys[i] = y.keys[T_PARAM - 1];
    x->keys_size++;

    // Persiste os três nós modificados no disco
    disk_write(T, &y);
    disk_write(T, &z);
    disk_write(T, x);
}

/**
 * @brief Insere uma chave em uma subárvore B cuja raiz `x` não esteja cheia.
 * 
 * @details Se `x` for folha, desloca as chaves maiores para a direita, insere `key` em
 *          ordem crescente e persiste `x` no disco. Caso contrário, localiza o filho apropriado
 *          para descer; se esse filho estiver cheio, invoca `btree_split_child()` preventivamente,
 *          reavalia em qual dos dois novos filhos deve prosseguir e relê o filho escolhido do disco.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó raiz em RAM (não-cheio) da subárvore alvo.
 * @param[in] key Chave inteira a ser inserida.
 */
void btree_insert_nonfull(BTree *T, Node *x, int key) {
    int i = x->keys_size - 1; // Começa pela última chave válida de `x`

    if (x->isLeaf) {
        // Desloca para a direita todas as chaves maiores que `key`
        while (i >= 0 && key < x->keys[i]) {
            x->keys[i + 1] = x->keys[i];
            i--;
        }

        // Insere `key` na posição ordenada, incrementa a contagem de chaves e grava no disco
        x->keys[i + 1] = key;
        x->keys_size++;
        disk_write(T, x);
    } else {
        // Encontra o índice do filho onde `key` deve ser inserida
        while (i >= 0 && key < x->keys[i]) {
            i--;
        }
        i++; // `i` agora aponta para o filho `x->childs[i]`

        Node child;
        disk_read(T, x->childs[i], &child);

        // Se o filho escolhido estiver cheio, divide-o antes de descer
        if (child.keys_size == 2 * T_PARAM - 1) {
            btree_split_child(T, x, i);

            // A chave mediana subiu para `x->keys[i]`.
            // Se `key` for maior que essa mediana, devemos descer pelo novo filho à direita (`i + 1`)
            if (key > x->keys[i]) {
                i++;
            }

            // Relê o filho escolhido do disco, pois o split modificou o filho esquerdo e criou o direito
            disk_read(T, x->childs[i], &child);
        }

        // Desce recursivamente para o filho não-cheio
        btree_insert_nonfull(T, &child, key);
    }
}

/**
 * @brief Insere uma nova chave em uma Árvore B mantendo todas as suas propriedades.
 * 
 * @details Trata três cenários:
 *          1. Árvore vazia: aloca uma raiz folha no disco, insere a chave e atualiza o cabeçalho;
 *          2. Raiz cheia (`2 * T_PARAM - 1` chaves): aloca uma nova raiz interna, vincula
 *             a raiz antiga como seu primeiro filho, persiste a nova estrutura, realiza o split e insere;
 *          3. Raiz não-cheia: repassa para `btree_insert_nonfull()`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B não-nula onde a chave será inserida.
 * @param[in] key Chave inteira (não existente na árvore original) a ser inserida.
 */
void btree_insert(BTree *T, int key) {
    // Caso 1: Árvore vazia, cria a raiz no disco
    if (T->header.root_offset == DISK_NULL) {
        Node r;
        disk_alloc_node(T, true, &r);

        r.keys[0] = key;
        r.keys_size = 1;
        disk_write(T, &r);

        T->header.root_offset = r.self_offset;
        disk_header_write(T);

        return;
    }

    Node r;
    disk_read(T, T->header.root_offset, &r);

    // Caso 2: A raiz está cheia, a árvore precisa crescer um nível para cima
    if (r.keys_size == 2 * T_PARAM - 1) {
        Node s;
        disk_alloc_node(T, false, &s); // A nova raiz é um nó interno

        T->header.root_offset = s.self_offset; // `s` vira a nova raiz da árvore
        s.childs[0] = r.self_offset;           // A raiz antiga vira o filho 0 de `s`
        r.parent = s.self_offset;              // Atualiza o offset pai da raiz antiga

        disk_write(T, &r);
        disk_write(T, &s);
        disk_header_write(T);

        btree_split_child(T, &s, 0);     // Divide a raiz antiga em dois filhos de `s`
        btree_insert_nonfull(T, &s, key); // Insere `key` a partir da nova raiz não-cheia
    } else {
        // Caso 3: A raiz não está cheia, insere diretamente descendo a partir dela
        btree_insert_nonfull(T, &r, key);
    }
}

/**
 * @brief Funde dois filhos adjacentes de um nó interno de uma Árvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó pai interno em RAM onde ocorrerá a fusão.
 * @param[in] idx Índice da chave separadora em `x->keys` (funde `childs[idx]` com `childs[idx + 1]`).
 */
void btree_merge(BTree *T, Node *x, int idx) {
    Node child;
    Node sibling;
    disk_read(T, x->childs[idx], &child);       // Filho à esquerda da chave separadora
    disk_read(T, x->childs[idx + 1], &sibling); // Filho à direita da chave separadora
    const int base = child.keys_size;           // Em chamadas padrão, `base == T_PARAM - 1`

    // Desce a chave separadora de `x` para o final de `child`
    child.keys[base] = x->keys[idx];

    // Copia todas as chaves de `sibling` para `child` logo após a chave separadora
    for (int i = 0; i < sibling.keys_size; i++) {
        child.keys[base + 1 + i] = sibling.keys[i];
    }

    // Se não forem folhas, transfere também todos os filhos de `sibling` para `child`
    if (!child.isLeaf) {
        for (int i = 0; i <= sibling.keys_size; i++) {
            child.childs[base + 1 + i] = sibling.childs[i];
            if (child.childs[base + 1 + i] != DISK_NULL) {
                Node moved;
                disk_read(T, child.childs[base + 1 + i], &moved);
                moved.parent = child.self_offset; // Atualiza o pai do filho transferido
                disk_write(T, &moved);
            }
        }
    }

    // Atualiza a quantidade total de chaves em `child`
    child.keys_size += sibling.keys_size + 1; // `+1`, pois a chave separadora foi inserida junto

    // Desloca as chaves restantes de `x` uma posição à esquerda para cobrir `idx`
    for (int i = idx + 1; i < x->keys_size; i++) {
        x->keys[i - 1] = x->keys[i];
    }

    // Desloca os offsets de filhos de `x` à direita de `sibling` uma posição à esquerda
    for (int i = idx + 2; i <= x->keys_size; i++) {
        x->childs[i - 1] = x->childs[i];
    }

    // Limpa a última posição de filho que ficou ociosa e decrementa o tamanho de `x`
    x->childs[x->keys_size] = DISK_NULL;
    x->keys_size--;

    // Persiste `child` e `x` no disco e devolve o bloco de `sibling` para a free-list
    disk_write(T, &child);
    disk_write(T, x);
    disk_free_node(T, sibling.self_offset);
}

/**
 * @brief Empresta uma chave do irmão esquerdo para o filho em `idx`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó pai interno em RAM.
 * @param[in] idx Índice do filho que receberá a chave emprestada.
 */
void btree_borrow_from_prev(BTree *T, Node *x, int idx) {
    Node child;
    Node sibling;
    disk_read(T, x->childs[idx], &child);
    disk_read(T, x->childs[idx - 1], &sibling);

    // Abre espaço na posição 0 de `child.keys` deslocando suas chaves à direita
    for (int i = child.keys_size - 1; i >= 0; i--) {
        child.keys[i + 1] = child.keys[i];
    }

    // Se `child` não for folha, desloca também seus offsets de filhos à direita
    if (!child.isLeaf) {
        for (int i = child.keys_size; i >= 0; i--) {
            child.childs[i + 1] = child.childs[i];
        }
    }

    // A chave separadora do pai desce para o início de `child`
    child.keys[0] = x->keys[idx - 1];

    // O último filho de `sibling` passa a ser o primeiro filho de `child`
    if (!child.isLeaf) {
        child.childs[0] = sibling.childs[sibling.keys_size];
        if (child.childs[0] != DISK_NULL) {
            Node moved;
            disk_read(T, child.childs[0], &moved);
            moved.parent = child.self_offset;
            disk_write(T, &moved);
        }
        sibling.childs[sibling.keys_size] = DISK_NULL; // Limpa a referência antiga em `sibling`
    }

    // A maior chave de `sibling` sobe para ocupar o lugar da separadora no pai `x`
    x->keys[idx - 1] = sibling.keys[sibling.keys_size - 1];

    child.keys_size++;
    sibling.keys_size--;

    disk_write(T, &child);
    disk_write(T, &sibling);
    disk_write(T, x);
}

/**
 * @brief Empresta uma chave do irmão direito para o filho em `idx`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó pai interno em RAM.
 * @param[in] idx Índice do filho que receberá a chave emprestada.
 */
void btree_borrow_from_next(BTree *T, Node *x, int idx) {
    Node child;
    Node sibling;
    disk_read(T, x->childs[idx], &child);
    disk_read(T, x->childs[idx + 1], &sibling);

    // A chave separadora do pai desce para o final de `child`
    child.keys[child.keys_size] = x->keys[idx];

    // O primeiro filho de `sibling` passa a ser o último filho de `child`
    if (!child.isLeaf) {
        child.childs[child.keys_size + 1] = sibling.childs[0];
        if (child.childs[child.keys_size + 1] != DISK_NULL) {
            Node moved;
            disk_read(T, child.childs[child.keys_size + 1], &moved);
            moved.parent = child.self_offset;
            disk_write(T, &moved);
        }
    }

    // A menor chave de `sibling` sobe para ocupar o lugar da separadora no pai `x`
    x->keys[idx] = sibling.keys[0];

    // Desloca as chaves restantes de `sibling` uma posição à esquerda
    for (int i = 1; i < sibling.keys_size; i++) {
        sibling.keys[i - 1] = sibling.keys[i];
    }

    // Se `sibling` não for folha, desloca seus filhos à esquerda e limpa a última posição
    if (!sibling.isLeaf) {
        for (int i = 1; i <= sibling.keys_size; i++) {
            sibling.childs[i - 1] = sibling.childs[i];
        }
        sibling.childs[sibling.keys_size] = DISK_NULL;
    }

    child.keys_size++;
    sibling.keys_size--;

    disk_write(T, &child);
    disk_write(T, &sibling);
    disk_write(T, x);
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
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in,out] x Ponteiro para o nó pai interno em RAM.
 * @param[in] idx Índice do filho de `x` que está com apenas `T_PARAM - 1` chaves.
 */
void btree_fill_child(BTree *T, Node *x, int idx) {
    if (idx > 0) {
        Node prev;
        disk_read(T, x->childs[idx - 1], &prev);
        if (prev.keys_size >= T_PARAM) {
            // Caso 3a: irmão esquerdo tem chaves sobrando
            btree_borrow_from_prev(T, x, idx);
            return;
        }
    }

    if (idx < x->keys_size) {
        Node next;
        disk_read(T, x->childs[idx + 1], &next);
        if (next.keys_size >= T_PARAM) {
            // Caso 3a: irmão direito tem chaves sobrando
            btree_borrow_from_next(T, x, idx);
            return;
        }
    }

    // Caso 3b: ambos os irmãos adjacentes têm apenas `T_PARAM - 1` chaves -> funde
    if (idx < x->keys_size) {
        btree_merge(T, x, idx);     // Funde `childs[idx]` com o irmão direito
    } else {
        btree_merge(T, x, idx - 1); // `idx` é o último filho: funde com o irmão esquerdo
    }
}

/**
 * @brief Remove recursivamente uma chave de uma subárvore B seguindo os casos do Cormen.
 * 
 * @details Mantém a invariante de que, ao entrar em qualquer nó `x` (exceto possivelmente a raiz),
 *          `x.keys_size >= T_PARAM`. Trata diretamente:
 *          - Caso 1: chave encontrada em uma folha;
 *          - Caso 2a/2b/2c: chave encontrada em um nó interno (substituição por predecessor,
 *            substituição por sucessor ou fusão dos filhos adjacentes);
 *          - Caso 3a/3b: chave não está em `x`, garantindo via `btree_fill_child()` que o filho
 *            escolhido tenha >= `T_PARAM` chaves antes da chamada recursiva.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] x_off Offset do nó raiz da subárvore atual no disco.
 * @param[in] key Chave inteira a ser removida.
 */
void btree_delete_rec(BTree *T, DiskOffset x_off, int key) {
    Node x;
    disk_read(T, x_off, &x);

    // Encontra o primeiro índice `idx` onde `x.keys[idx] >= key`
    int idx = 0;
    while (idx < x.keys_size && x.keys[idx] < key) {
        idx++;
    }

    // --- A chave `key` foi encontrada diretamente no nó `x` ---
    if (idx < x.keys_size && x.keys[idx] == key) {
        if (x.isLeaf) {
            // Caso 1: `x` é folha, remove `x.keys[idx]` deslocando o restante à esquerda
            for (int i = idx + 1; i < x.keys_size; i++) {
                x.keys[i - 1] = x.keys[i];
            }
            x.keys_size--;
            disk_write(T, &x);
        } else {
            // Caso 2: `x` é nó interno
            Node left_child;
            Node right_child;
            disk_read(T, x.childs[idx], &left_child);
            disk_read(T, x.childs[idx + 1], &right_child);

            if (left_child.keys_size >= T_PARAM) {
                // Caso 2a: filho esquerdo tem >= `T_PARAM` chaves -> substitui pelo predecessor
                int pred = btree_maximum(T, left_child.self_offset);
                x.keys[idx] = pred;
                disk_write(T, &x); // Persiste `x` antes da recursão
                btree_delete_rec(T, left_child.self_offset, pred);
            } else if (right_child.keys_size >= T_PARAM) {
                // Caso 2b: filho direito tem >= `T_PARAM` chaves -> substitui pelo sucessor
                int succ = btree_minimum(T, right_child.self_offset);
                x.keys[idx] = succ;
                disk_write(T, &x); // Persiste `x` antes da recursão
                btree_delete_rec(T, right_child.self_offset, succ);
            } else {
                // Caso 2c: ambos têm `T_PARAM - 1` chaves -> funde `left_child`, `key` e `right_child`
                DiskOffset merged_off = x.childs[idx];
                btree_merge(T, &x, idx);
                // Agora `key` está dentro de `merged_off` (que tem `2 * T_PARAM - 1` chaves)
                btree_delete_rec(T, merged_off, key);
            }
        }
    } else {
        // --- A chave `key` não está em `x` ---
        if (x.isLeaf) {
            // Chegou a uma folha sem encontrar: a chave não existe na árvore
            return;
        }

        // Registra se `key` deve estar na subárvore do último filho de `x`
        bool is_last_child = (idx == x.keys_size);

        // Caso 3: se o filho onde vamos descer só tem `T_PARAM - 1` chaves, reforça-o antes
        Node child;
        disk_read(T, x.childs[idx], &child);
        if (child.keys_size < T_PARAM) {
            btree_fill_child(T, &x, idx);
        }

        // Se o último filho foi fundido com o penúltimo, `x.keys_size` diminuiu em 1
        // e o nó fundido agora está em `idx - 1`
        if (is_last_child && idx > x.keys_size) {
            btree_delete_rec(T, x.childs[idx - 1], key);
        } else {
            btree_delete_rec(T, x.childs[idx], key);
        }
    }
}

/**
 * @brief Remove uma chave de uma Árvore B mantendo todas as suas propriedades.
 * 
 * @details Delega a remoção para `btree_delete_rec()` e, ao retornar, relê a raiz do disco
 *          para verificar se ela ficou sem chaves:
 *          - Se a raiz era folha, a árvore ficou vazia (`root_offset = DISK_NULL`);
 *          - Se a raiz era nó interno, seu único filho restante assume como
 *            nova raiz, reduzindo a altura da árvore em 1.
 *          Em ambos os casos, o cabeçalho é atualizado e a raiz antiga é liberada na free-list.
 * 
 * @param[in,out] T Ponteiro para a Árvore B onde a chave será removida.
 * @param[in] key Chave inteira a ser removida.
 */
void btree_delete(BTree *T, int key) {
    if (!T || T->header.root_offset == DISK_NULL) {
        return; // Árvore vazia: nada a remover
    }

    btree_delete_rec(T, T->header.root_offset, key);

    // Relê a raiz do disco para verificar se ficou vazia após a remoção
    Node root;
    disk_read(T, T->header.root_offset, &root);

    if (root.keys_size == 0) {
        DiskOffset old_root_off = root.self_offset;

        if (root.isLeaf) {
            // A última chave da árvore foi removida: árvore volta ao estado vazio (`DISK_NULL`)
            T->header.root_offset = DISK_NULL;
        } else {
            // A altura da árvore encolhe em 1: o filho resultante do merge vira a nova raiz
            T->header.root_offset = root.childs[0];
            Node new_root;
            disk_read(T, T->header.root_offset, &new_root);
            new_root.parent = DISK_NULL;
            disk_write(T, &new_root);
        }

        disk_header_write(T);
        disk_free_node(T, old_root_off);
    }
}

/**
 * @brief Imprime recursivamente (em-ordem) todas as chaves de uma subárvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] n_off Offset do nó raiz da subárvore a ser impressa.
 */
void btree_printRec(BTree *T, DiskOffset n_off) {
    if (n_off == DISK_NULL) {
        return;
    }

    Node n;
    disk_read(T, n_off, &n);

    for (int i = 0; i < n.keys_size; i++) {
        if (!n.isLeaf) {
            btree_printRec(T, n.childs[i]);
        }
        printf("%02d ", n.keys[i]);
    }

    if (!n.isLeaf) {
        btree_printRec(T, n.childs[n.keys_size]);
    }
}

/**
 * @brief Imprime uma representação textual linear (em-ordem) de uma Árvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B a ser impressa.
 */
void btree_print(BTree *T) {
    printf("BTree: [ ");

    if (T) {
        btree_printRec(T, T->header.root_offset);
    }

    printf("]\n");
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
 * @brief Imprime recursivamente a estrutura hierárquica de uma subárvore B no terminal.
 * 
 * @details Utiliza indentação proporcional à profundidade para
 *          exibir cada nó com todas as suas chaves agrupadas entre colchetes, seguido
 *          pelos seus filhos da esquerda para a direita.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] root_off Offset do nó raiz da subárvore a ser impressa.
 * @param[in] depth Profundidade atual do nó (deve ser `0` na chamada inicial para a raiz).
 */
void btree_printTreeRec(BTree *T, DiskOffset root_off, int depth) {
    if (root_off == DISK_NULL) {
        return;
    }

    Node root;
    disk_read(T, root_off, &root);

    // Imprime a indentação correspondente ao nível atual
    for (int i = 0; i < depth * TAB_SIZE; i++) {
        printf(" ");
    }

    // Imprime todas as chaves agrupadas neste nó
    printf("[ ");
    for (int i = 0; i < root.keys_size; i++) {
        printf("%02d ", root.keys[i]);
    }
    printf("]\n");

    // Desce recursivamente para todos os filhos deste nó
    if (!root.isLeaf) {
        for (int i = 0; i <= root.keys_size; i++) {
            btree_printTreeRec(T, root.childs[i], depth + 1);
        }
    }
}

/**
 * @brief Imprime uma representação textual da estrutura hierárquica completa de uma Árvore B.
 * 
 * @param[in,out] T Ponteiro para a Árvore B a ser representada.
 */
void btree_printTree(BTree *T) {
    if (!T || T->header.root_offset == DISK_NULL) {
        printf("(árvore vazia)\n");
        return;
    }

    btree_printTreeRec(T, T->header.root_offset, 0);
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
 * @brief Insere um inteiro em um arranjo já ordenado mantendo a ordenação crescente.
 * 
 * @details Desloca para a direita os elementos maiores que `value` (como um passo do
 *          Insertion Sort) e insere `value` na posição correta, evitando a necessidade
 *          de reordenar o vetor inteiro com `qsort()` a cada passo do teste.
 * 
 * @param[in,out] arr Ponteiro para o arranjo ordenado (com capacidade para ao menos `N + 1` itens).
 * @param[in] N Quantidade atual de elementos válidos no arranjo.
 * @param[in] value Valor inteiro a ser inserido.
 * 
 * @return O novo tamanho do arranjo (`N + 1`).
 */
int arr_insert_sorted(int *arr, int N, int value) {
    int i = N - 1;

    while (i >= 0 && arr[i] > value) {
        arr[i + 1] = arr[i];
        i--;
    }

    arr[i + 1] = value;

    return N + 1;
}

/**
 * @brief Embaralha aleatoriamente os elementos de um arranjo no lugar (Fisher-Yates).
 * 
 * @param[in,out] arr Ponteiro para o arranjo de inteiros a ser embaralhado.
 * @param[in] N Quantidade de elementos contidos no arranjo.
 */
void arr_shuffle(int *arr, const int N) {
    for (int i = N - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        swap(&arr[i], &arr[j]);
    }
}

/**
 * @brief Percorre uma subárvore B em-ordem e armazena suas chaves em um vetor com checagem de limite.
 * 
 * @details Funciona de forma semelhante a `btree_store()`, porém interrompe imediatamente com
 *          `false` caso a árvore possua mais chaves do que `max_size`. Isso evita estouro de
 *          buffer e dispensa uma travessia prévia com `btree_size()`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] nd_off Offset do nó raiz da subárvore a ser percorrida.
 * @param[out] arr Ponteiro para o vetor onde as chaves serão gravadas.
 * @param[in,out] index Ponteiro para o índice de escrita atual (deve iniciar em `0`).
 * @param[in] max_size Capacidade máxima esperada de chaves em `arr`.
 * 
 * @return Status da extração.
 * 
 * @retval - `true`: se todas as chaves foram extraídas sem exceder `max_size`;
 * @retval - `false`: se a subárvore contiver mais do que `max_size` chaves.
 */
bool btree_store_checked(BTree *T, DiskOffset nd_off, int *arr, int *index, const int max_size) {
    if (nd_off == DISK_NULL) {
        return true;
    }

    Node nd;
    disk_read(T, nd_off, &nd);

    for (int i = 0; i < nd.keys_size; i++) {
        if (!nd.isLeaf) {
            if (!btree_store_checked(T, nd.childs[i], arr, index, max_size)) {
                return false;
            }
        }

        if (*index >= max_size) {
            return false; // A árvore contém mais chaves do que o esperado
        }
        arr[(*index)++] = nd.keys[i];
    }

    if (!nd.isLeaf) {
        if (!btree_store_checked(T, nd.childs[nd.keys_size], arr, index, max_size)) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Verifica se uma Árvore B possui exatamente as mesmas chaves (em-ordem)
 *        de um vetor de referência já ordenado, sem alocar memória dinâmica.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco a ser verificada.
 * @param[in] sorted_data Ponteiro para o vetor de referência (obrigatoriamente em ordem crescente).
 * @param[in] N Quantidade de elementos contidos em `sorted_data`.
 * @param[out] scratch_buf Vetor auxiliar pré-alocado de tamanho >= `N` para receber o percurso.
 * 
 * @return Resultado da validação dos dados.
 * 
 * @retval - `true`: se a árvore contiver exatamente as mesmas `N` chaves em ordem crescente;
 * @retval - `false`: caso a quantidade ou qualquer chave divirja.
 */
bool btree_check_sorted(BTree *T, const int *const sorted_data, const int N, int *scratch_buf) {
    if (N == 0) {
        return (!T || T->header.root_offset == DISK_NULL); // Convenção: árvore vazia deve ter `root_offset == DISK_NULL`
    }
    if (!T || T->header.root_offset == DISK_NULL) {
        return false;
    }

    int index = 0;
    if (!btree_store_checked(T, T->header.root_offset, scratch_buf, &index, N)) {
        return false; // Havia mais do que `N` chaves na árvore
    }

    if (index != N) {
        return false; // Havia menos do que `N` chaves na árvore
    }

    for (int i = 0; i < N; i++) {
        if (sorted_data[i] != scratch_buf[i]) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Valida recursivamente todas as invariantes estruturais de uma subárvore B em disco.
 * 
 * @details Verifica para cada nó visitado:
 *          1. Consistência de `self_offset` e integridade do offset `parent`;
 *          2. Limites de ocupação: `[1, 2t-1]` na raiz e `[t-1, 2t-1]` nos demais nós;
 *          3. Ordenação estrita crescente das chaves dentro do nó e respeito aos limites de intervalo
 *             `(min_key, max_key)` impostos pelos ancestrais;
 *          4. Profundidade uniforme de todas as folhas (via `leaf_depth`);
 *          5. Consistência entre `isLeaf` e os offsets em `childs` (filhos ativos diferentes de
 *             `DISK_NULL` em nós internos e todas as posições ociosas iguais a `DISK_NULL`).
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco.
 * @param[in] n_off Offset do nó atual a ser validado.
 * @param[in] expected_parent Offset esperado para `n.parent` (`DISK_NULL` na raiz).
 * @param[in] min_key Ponteiro para o limite inferior exclusivo das chaves de `n` (ou `NULL`).
 * @param[in] max_key Ponteiro para o limite superior exclusivo das chaves de `n` (ou `NULL`).
 * @param[in] depth Profundidade atual do nó (raiz = `0`).
 * @param[in,out] leaf_depth Ponteiro para a profundidade de referência das folhas (inicia em `-1`).
 * @param[in] is_root Indica se `n` é o nó raiz da Árvore B.
 * 
 * @return Resultado da validação da subárvore.
 * 
 * @retval - `true`: se todos os nós respeitam integralmente as propriedades da Árvore B;
 * @retval - `false`: caso qualquer invariante estrutural seja violada.
 */
bool valid_btree_node(
            BTree *T,
            DiskOffset n_off,
            DiskOffset expected_parent,
            const int *min_key,
            const int *max_key,
            int depth,
            int *leaf_depth,
            bool is_root
        ) {
    if (n_off == DISK_NULL) {
        return false; // Um offset de filho ativo nunca pode ser DISK_NULL
    }

    Node n;
    disk_read(T, n_off, &n);

    // 1. Valida a consistência do próprio offset e a integridade bidirecional de `parent`
    if (n.self_offset != n_off || n.parent != expected_parent) {
        return false;
    }

    // 2. Valida os limites de ocupação de chaves (`keys_size`)
    // Na convenção adotada (`root_offset == DISK_NULL` quando vazia), toda raiz existente tem >= 1 chave
    const int min_keys = is_root ? 1 : (T_PARAM - 1);
    const int max_keys = 2 * T_PARAM - 1;
    if (n.keys_size < min_keys || n.keys_size > max_keys) {
        return false;
    }

    // 3. Valida a ordenação das chaves do nó e limites de intervalo entre nós, Propriedades 1 e 3
    for (int i = 0; i < n.keys_size; i++) {
        if (i > 0 && n.keys[i - 1] >= n.keys[i]) {
            return false; // Chaves fora de ordem ou duplicadas dentro do nó
        }
        if (min_key && n.keys[i] <= *min_key) {
            return false; // Chave viola o piso definido pelos ancestrais
        }
        if (max_key && n.keys[i] >= *max_key) {
            return false; // Chave viola o teto definido pelos ancestrais
        }
    }

    // 4. Regras específicas de nós folha, Propriedades 2 e 4
    if (n.isLeaf) {
        // Todas as folhas devem estar exatamente na mesma profundidade
        if (*leaf_depth == -1) {
            *leaf_depth = depth;
        } else if (depth != *leaf_depth) {
            return false;
        }

        // Validação estrutural: nenhum offset de filho pode estar preenchido em uma folha
        for (int i = 0; i < 2 * T_PARAM; i++) {
            if (n.childs[i] != DISK_NULL) {
                return false;
            }
        }

        return true;
    }

    // 5. Regras específicas de nós internos: valida os `keys_size + 1` filhos ativos
    for (int i = 0; i <= n.keys_size; i++) {
        const int *child_min = (i == 0) ? min_key : &n.keys[i - 1];
        const int *child_max = (i == n.keys_size) ? max_key : &n.keys[i];

        if (!valid_btree_node(T, n.childs[i], n.self_offset, child_min, child_max, depth + 1, leaf_depth, false)) {
            return false;
        }
    }

    // Validação estrutural: posições ociosas de `childs` devem permanecer em `DISK_NULL`
    for (int i = n.keys_size + 1; i < 2 * T_PARAM; i++) {
        if (n.childs[i] != DISK_NULL) {
            return false;
        }
    }

    return true;
}

/**
 * @brief Valida estruturalmente se uma árvore obedece a todas as propriedades
 *        de uma Árvore B de grau mínimo `T_PARAM`.
 * 
 * @param[in,out] T Ponteiro para a Árvore B em disco a ser validada.
 * 
 * @return Resultado da validação completa da árvore.
 * 
 * @retval - `true`: se for uma Árvore B perfeitamente válida (incluindo árvore vazia);
 * @retval - `false`: caso qualquer propriedade estrutural seja violada.
 */
bool valid_btree(BTree *T) {
    if (!T || T->header.root_offset == DISK_NULL) {
        return true; // Uma árvore vazia (`DISK_NULL`) é válida
    }

    int leaf_depth = -1; // Será fixado pela primeira folha visitada
    return valid_btree_node(T, T->header.root_offset, DISK_NULL, NULL, NULL, 0, &leaf_depth, true);
}

/**
 * @brief Executa e valida um único cenário completo de inserções e remoções em uma Árvore B.
 * 
 * @details Aloca uma Árvore B vazia, insere todas as chaves de `data_insert` e depois remove
 *          todas as chaves de `data_remove`. A cada operação, valida dados em-ordem
 *          (`btree_check_sorted()`), invariantes estruturais (`valid_btree()`) e busca (`btree_search()`).
 * 
 * @param[in] data_insert Sequência de `N` chaves a serem inseridas.
 * @param[in] data_remove Sequência de `N` chaves a serem removidas.
 * @param[in] N Quantidade de elementos nas sequências.
 * @param[out] expected Buffer pré-alocado de tamanho >= `N` para manter o conjunto esperado ordenado.
 * @param[out] tree_buf Buffer pré-alocado de tamanho >= `N` para extrair as chaves da árvore.
 * @param[in] test_id Identificador numérico do teste (usado apenas na impressão via `SHOW_STEPS`).
 * @param[in] allow_trace Permite a impressão detalhada caso `SHOW_STEPS` esteja definido.
 * 
 * @return Código de status do cenário.
 * 
 * @retval - `0`: A árvore permaneceu válida durante o cenário de teste;
 * @retval - `1`: Falha na alocação de memória para os arranjos auxiliares;
 * @retval - `2`: Falha na alocação de memória para a estrutura da árvore (`btree_alloc`);
 * @retval - `3`: Inconsistência de dados (`btree_check_sorted` falhou) após uma INSERÇÃO;
 * @retval - `4`: Estrutura inválida (`valid_btree` falhou) após uma INSERÇÃO;
 * @retval - `5`: Falha na busca (`btree_search` não encontrou a chave recém-inserida);
 * @retval - `6`: Inconsistência de dados (`btree_check_sorted` falhou) após uma REMOÇÃO;
 * @retval - `7`: Estrutura inválida (`valid_btree` falhou) após uma REMOÇÃO;
 * @retval - `8`: Falha na busca (`btree_search` ainda encontrou uma chave recém-removida).
 */
int run_btree_scenario(
            const int *data_insert,
            const int *data_remove,
            const int N,
            int *expected,
            int *tree_buf,
            unsigned long long test_id,
            bool allow_trace
        ) {
    // Faz o compilador não gerar avisos de variável não utilizada
    (void) test_id;
    (void) allow_trace;

    BTree *T = btree_create(BTREE_FILENAME);
    if (!T) {
        return 2; // Falhou ao criar a árvore em disco
    }

    #ifdef SHOW_STEPS
        if (allow_trace) {
            printf("\n----------- teste nº %llu -----------\n", test_id);
            printf("Ordem de inserção -> ");
            data_print(data_insert, N);
            printf("Ordem de remoção  -> ");
            data_print(data_remove, N);
            printf("\n");
        }
    #endif

    int expected_size = 0;

    // --- Inserções ---
    for (int i = 0; i < N; i++) {
        const int key = data_insert[i];
        btree_insert(T, key);
        expected_size = arr_insert_sorted(expected, expected_size, key);

        #ifdef SHOW_STEPS
            if (allow_trace) {
                printf(">> Inserido %02d:\n", key);
                btree_print(T);
                btree_printTree(T);
                printf("\n");
            }
        #endif

        if (!btree_check_sorted(T, expected, expected_size, tree_buf)) {
            btree_close(T);
            return 3; // Dados inconsistentes após inserção
        }

        if (!valid_btree(T)) {
            btree_close(T);
            return 4; // Estrutura B-Tree inválida após inserção
        }

        BTreeSearchResult res = btree_search(T, T->header.root_offset, key);
        if (res.node_offset == DISK_NULL || res.index < 0) {
            btree_close(T);
            return 5; // `btree_search` falhou após inserção
        }

        Node found_node;
        disk_read(T, res.node_offset, &found_node);
        if (res.index >= found_node.keys_size || found_node.keys[res.index] != key) {
            btree_close(T);
            return 5; // `btree_search` retornou nó/índice inconsistente após inserção
        }
    }

    #ifdef SHOW_STEPS
        if (allow_trace) {
            printf("Árvore após todas as INSERÇÕES:\n");
            btree_printTree(T);
            printf("\n");
        }
    #endif

    // --- Remoções ---
    for (int i = 0; i < N; i++) {
        const int key = data_remove[i];
        btree_delete(T, key);
        expected_size = arr_remove(expected, expected_size, key);

        #ifdef SHOW_STEPS
            if (allow_trace) {
                printf(">> Removido %02d:\n", key);
                btree_print(T);
                btree_printTree(T);
                printf("\n");
            }
        #endif

        if (!btree_check_sorted(T, expected, expected_size, tree_buf)) {
            btree_close(T);
            return 6; // Dados inconsistentes após remoção
        }

        if (!valid_btree(T)) {
            btree_close(T);
            return 7; // Estrutura B-Tree inválida após remoção
        }

        BTreeSearchResult res = btree_search(T, T->header.root_offset, key);
        if (res.node_offset != DISK_NULL || res.index != -1) {
            btree_close(T);
            return 8; // `btree_search` falhou após remoção
        }
    }

    #ifdef SHOW_STEPS
        if (allow_trace) {
            printf("Árvore após todas as REMOÇÕES:\n");
            btree_printTree(T);
            printf("\n");
        }
    #endif

    btree_close(T);
    return 0;
}

/**
 * @brief Valida exaustivamente a Árvore B testando todas as permutações possíveis
 *        de inserções e remoções para um conjunto de entrada.
 * 
 * @details Para cada par de permutações `(inserção, remoção)` gerado via `perm_next()`,
 *          insere todos os `N` elementos um a um e depois os remove um a um. A cada operação,
 *          verifica a consistência das chaves em-ordem (`btree_check_sorted`), todas as
 *          invariantes estruturais (`valid_btree`) e a corretude da busca (`btree_search`).
 * 
 * @param[in] data_base Arranjo contendo o conjunto de chaves para os testes (deve estar ordenado!).
 * @param[in] N Tamanho do arranjo `data_base`.
 * @param[out] tested_count Ponteiro para armazenar o total de permutações validadas com sucesso.
 * 
 * @return Código de retorno do resultado da validação.
 * 
 * @retval - `0`: A árvore permaneceu válida em 100% dos cenários de teste;
 * @retval - `1`: Falha na alocação de memória para os arranjos auxiliares;
 * @retval - `2`: Falha na alocação de memória para a estrutura da árvore (`btree_alloc`);
 * @retval - `3`: Inconsistência de dados (`btree_check_sorted` falhou) após uma INSERÇÃO;
 * @retval - `4`: Estrutura inválida (`valid_btree` falhou) após uma INSERÇÃO;
 * @retval - `5`: Falha na busca (`btree_search` não encontrou a chave recém-inserida);
 * @retval - `6`: Inconsistência de dados (`btree_check_sorted` falhou) após uma REMOÇÃO;
 * @retval - `7`: Estrutura inválida (`valid_btree` falhou) após uma REMOÇÃO;
 * @retval - `8`: Falha na busca (`btree_search` ainda encontrou a chave recém-removida).
 */
int brute_force_btree_validation(const int *data_base, const int N, unsigned long long *tested_count) {
    int status = 0; // Inicializado com "Sucesso"

    int *data_insert = (int *) malloc(sizeof(int) * N);
    int *data_remove = (int *) malloc(sizeof(int) * N);
    int *expected = (int *) malloc(sizeof(int) * N);
    int *tree_buf = (int *) malloc(sizeof(int) * N);

    if (!data_insert || !data_remove || !expected || !tree_buf) {
        status = 1;
        goto cleanup;
    }

    memcpy(data_insert, data_base, sizeof(int) * N);
    *tested_count = 0ULL; // Número de permutações validadas com sucesso

    do { // Loop de Inserção
        memcpy(data_remove, data_base, sizeof(int) * N);

        do { // Loop de Remoção
            status = run_btree_scenario(data_insert, data_remove, N, expected, tree_buf, (*tested_count) + 1, true);

            if (status != 0) {
                goto cleanup;
            }

            (*tested_count)++;
        } while (perm_next(data_remove, N));
    } while (perm_next(data_insert, N));

cleanup:
    if (tree_buf) free(tree_buf);
    if (expected) free(expected);
    if (data_remove) free(data_remove);
    if (data_insert) free(data_insert);

    return status;
}

/**
 * @brief Executa testes de estresse com árvores profundas (altura >= 3) combinando padrões
 *        determinísticos (crescente/decrescente) e aleatórios (Fisher-Yates).
 * 
 * @param[in] N Quantidade de chaves por cenário.
 * @param[in] random_rounds Quantidade de rodadas aleatórias além dos 4 cenários determinísticos.
 * @param[in] seed Semente para a `srand()` dos cenários aleatórios.
 * @param[out] tested_count Ponteiro para armazenar o total de cenários validados com sucesso.
 * 
 * @return Código de status do cenário.
 * 
 * @retval - `0`: A árvore permaneceu válida durante o teste de estresse;
 * @retval - `2`: Falha na alocação de memória para a estrutura da árvore (`btree_alloc`);
 * @retval - `3`: Inconsistência de dados (`btree_check_sorted` falhou) após uma INSERÇÃO;
 * @retval - `4`: Estrutura inválida (`valid_btree` falhou) após uma INSERÇÃO;
 * @retval - `5`: Falha na busca (`btree_search` não encontrou a chave recém-inserida);
 * @retval - `6`: Inconsistência de dados (`btree_check_sorted` falhou) após uma REMOÇÃO;
 * @retval - `7`: Estrutura inválida (`valid_btree` falhou) após uma REMOÇÃO;
 * @retval - `8`: Falha na busca (`btree_search` ainda encontrou uma chave recém-removida).
 */
int stress_test_btree(const int N, const int random_rounds, const unsigned int seed, unsigned long long *tested_count) {
    int status = 0;

    int *data_base = (int *) malloc(sizeof(int) * N);
    int *data_insert = (int *) malloc(sizeof(int) * N);
    int *data_remove = (int *) malloc(sizeof(int) * N);
    int *expected = (int *) malloc(sizeof(int) * N);
    int *tree_buf = (int *) malloc(sizeof(int) * N);

    if (!data_base || !data_insert || !data_remove || !expected || !tree_buf) {
        status = 1;
        goto cleanup;
    }

    for (int i = 0; i < N; i++) {
        data_base[i] = i + 1;
    }

    srand(seed);
    *tested_count = 0ULL;

    // --- Cenário Crescente/Decrescente ---
    for (int ins_desc = 0; ins_desc <= 1; ins_desc++) {
        for (int rem_desc = 0; rem_desc <= 1; rem_desc++) {
            memcpy(data_insert, data_base, sizeof(int) * N);
            memcpy(data_remove, data_base, sizeof(int) * N);

            if (ins_desc) perm_invert(data_insert, 0, N - 1);
            if (rem_desc) perm_invert(data_remove, 0, N - 1);

            status = run_btree_scenario(data_insert, data_remove, N, expected, tree_buf, (*tested_count) + 1, false);

            if (status != 0) {
                goto cleanup;
            }
            (*tested_count)++;
        }
    }

    // --- Cenário Aleatório ---
    for (int r = 0; r < random_rounds; r++) {
        memcpy(data_insert, data_base, sizeof(int) * N);
        memcpy(data_remove, data_base, sizeof(int) * N);

        arr_shuffle(data_insert, N);
        arr_shuffle(data_remove, N);

        status = run_btree_scenario(data_insert, data_remove, N, expected, tree_buf, (*tested_count) + 1, false);

        if (status != 0) {
            goto cleanup;
        }
        (*tested_count)++;
    }

cleanup:
    free(tree_buf);
    free(expected);
    free(data_remove);
    free(data_insert);
    free(data_base);

    return status;
}

/**
 * @brief Exibe a mensagem detalhada correspondente a um código de falha das baterias de teste.
 * 
 * @param[in] suite_name Nome identificador da bateria que falhou.
 * @param[in] status Código numérico de erro retornado (`1` a `8`).
 * @param[in] passed_count Quantidade de cenários validados antes da falha.
 */
void print_validation_error(const char *suite_name, const int status, const unsigned long long passed_count) {
    printf("\nErro na bateria de testes [%s]: Testes abortados prematuramente.\n", suite_name);
    printf("(Cenários bem sucedidos antes da falha: %llu)\n", passed_count);
    printf("Detalhamento do erro: ");

    switch (status) {
        case 1:
            printf("Código [1]: Falha de alocação de memória (arranjos auxiliares).\n");
            break;
        case 2:
            printf("Código [2]: Falha ao criar/abrir a árvore em disco (\"btree_create\").\n");
            break;
        case 3:
            printf("Código [3]: Inconsistência nos dados (\"btree_check_sorted\" falhou) após uma inserção.\n");
            break;
        case 4:
            printf("Código [4]: Estrutura inválida (\"valid_btree\" falhou) após uma inserção.\n");
            break;
        case 5:
            printf("Código [5]: Falha na busca (\"btree_search\" não encontrou chave recém-inserida).\n");
            break;
        case 6:
            printf("Código [6]: Inconsistência nos dados (\"btree_check_sorted\" falhou) após uma remoção.\n");
            break;
        case 7:
            printf("Código [7]: Estrutura inválida (\"valid_btree\" falhou) após uma remoção.\n");
            break;
        case 8:
            printf("Código [8]: Falha na busca (\"btree_search\" encontrou chave já removida).\n");
            break;
        default:
            printf("Código [?]: Erro desconhecido.\n");
            break;
    }

    printf("\n");
}

int main() {
    // --- Bateria 1: Força Bruta (Permutações Exaustivas) ---
    int DATA_BASE[] = {1, 2, 3, 4, 5};
    const int N_BRUTE = sizeof(DATA_BASE) / sizeof(int); // Tamanho do arranjo `DATA_BASE`

    // Garante que o arranjo base está na menor permutação lexicográfica possível (ordenado em ordem crescente)
    qsort(DATA_BASE, N_BRUTE, sizeof(int), int_comp); 

    unsigned long long permutacoesTestadas = 0ULL;

    printf("\n[1/2] Iniciando bateria de força bruta (T_PARAM = %d, N = %d)...\n", T_PARAM, N_BRUTE);

    int status = brute_force_btree_validation(DATA_BASE, N_BRUTE, &permutacoesTestadas);

    if (status != 0) {
        print_validation_error("Força Bruta", status, permutacoesTestadas);
        return EXIT_FAILURE;
    }

    printf("OK: %llu permutações distintas validadas com sucesso!\n", permutacoesTestadas);

    // --- Bateria 2: Stress Test (Árvores Profundas) ---
    const int N_STRESS = 500;
    const int RANDOM_ROUNDS = 20;
    const unsigned int SEED = 42U;

    unsigned long long cenariosStress = 0ULL;

    printf(
        "\n[2/2] Iniciando Stress Test (T_PARAM = %d, N = %d, %d rodadas aleatórias, seed = %u)...\n",
        T_PARAM, N_STRESS, RANDOM_ROUNDS, SEED
    );

    status = stress_test_btree(N_STRESS, RANDOM_ROUNDS, SEED, &cenariosStress);

    if (status != 0) {
        print_validation_error("Stress Test", status, cenariosStress);

        return EXIT_FAILURE;
    }

    printf("OK: %llu cenários de estresse validados com sucesso!\n\n", cenariosStress);

    return EXIT_SUCCESS;
}
