# Inserção (dividir nós cheios antes de descer)

## Passo 0: Preparação na raiz (grau mínimo `t`, chave distinta `k`):
- Se a árvore estiver vazia, crie uma raiz folha com `k` e encerre.
- Se a raiz estiver cheia (`2t - 1` chaves), crie uma nova raiz interna vazia, faça a raiz antiga virar seu `filho 0` e aplique um **Split** nesse filho (divide em dois nós de `t - 1` chaves e sobe a `t`-ésima chave como mediana; se não for folha, os `t` primeiros filhos ficam na metade esquerda e os `t` últimos vão para a direita).
- Seja `x` o nó atual (iniciando na raiz, sempre com `< 2t - 1` chaves). Se `x` for nó interno, seja `c` o filho de `x` por onde a busca por `k` desceria. Repita até encerrar:

### Caso 1 - `x` é folha
* **O que fazer:** Insira `k` em ordem crescente dentro de `x`.
* **Próximo passo:** Encerre aqui.

### Caso 2 - `x` é nó interno e `c` não está cheio (`< 2t - 1` chaves)
* **O que fazer:** Nada a alterar em `x`.
* **Próximo passo:** Ponteiro `x` desce para `c` e recomeça.

### Caso 3 - `x` é nó interno e `c` está cheio (`2t - 1` chaves)
* **O que fazer:** Aplique **Split** em `c` (duas metades de `t - 1` chaves; a `t`-ésima chave sobe para `x` separando as duas metades; se `c` não for folha, os `t` primeiros filhos ficam na metade esquerda e os `t` últimos vão para a direita).
* **Próximo passo:** Compare `k` com a mediana que subiu: ponteiro `x` desce para a metade esquerda (`k < mediana`) ou direita (`k > mediana`) e recomeça.

---

# Remoção (reforçar filhos com `t - 1` chaves antes de descer)

## Passo 0: Início e condição de parada (grau mínimo `t`, chave `k`):
- Se a árvore estiver vazia, encerre. Caso contrário, seja `x` o nó atual (iniciando na raiz).
- Se `x` for folha e `k` não estiver em `x`, `k` não existe na árvore: encerre (mantendo eventuais ajustes feitos na descida e verificando a raiz).
- Se `k` não estiver em `x` (e `x` for nó interno), seja `c` o filho de `x` por onde a busca por `k` desceria.
- **Ao encerrar qualquer caso**, verifique a raiz: se ela ficar com `0` chaves, a árvore fica vazia (se era folha) ou o `filho 0` vira a nova raiz, diminuindo a altura em 1 (se era nó interno).

### Caso 1 - `k` está em `x` e `x` é folha
* **O que fazer:** Remova `k` de `x` (mantendo o restante em ordem).
* **Próximo passo:** Encerre aqui (verificando se a raiz ficou vazia).

### Caso 2a - `k` está em `x` (nó interno) e o filho à esquerda de `k` tem `>= t` chaves
* **O que fazer:** Encontre o predecessor `pred` (entre no filho esquerdo e desça sempre pelo último filho até a folha, pegando a última chave) e substitua `k` por `pred` em `x`.
* **Próximo passo:** Ponteiro `x` desce para o filho esquerdo e recomeça buscando remover `pred` (descendo passo a passo, sem apagar direto na folha).

### Caso 2b - `k` está em `x` (nó interno), Caso 2a não se aplica e o filho à direita de `k` tem `>= t` chaves
* **O que fazer:** Encontre o sucessor `succ` (entre no filho direito e desça sempre pelo primeiro filho até a folha, pegando a primeira chave) e substitua `k` por `succ` em `x`.
* **Próximo passo:** Ponteiro `x` desce para o filho direito e recomeça buscando remover `succ` (descendo passo a passo, sem apagar direto na folha).

### Caso 2c - `k` está em `x` (nó interno) e ambos os filhos adjacentes a `k` têm `t - 1` chaves
* **O que fazer:** Faça a fusão (**Merge**) do filho esquerdo, da chave `k` (que desce de `x`) e do filho direito em um único nó de `2t - 1` chaves (se não forem folhas, mantenha os filhos do esquerdo seguidos dos filhos do direito).
* **Próximo passo:** Ponteiro `x` desce para esse nó fundido e recomeça buscando remover `k`.

### Caso 3 - `k` não está em `x` (nó interno) e `c` já tem `>= t` chaves
* **O que fazer:** Nada a alterar em `x`.
* **Próximo passo:** Ponteiro `x` desce para `c` e recomeça.

### Caso 3a - `k` não está em `x` (nó interno), `c` tem `t - 1` chaves e um irmão imediato tem `>= t` chaves
* **O que fazer:** Peça emprestado (**Borrow**) passando pelo pai `x`, testando o **irmão esquerdo primeiro** e só usando o **direito** se o esquerdo não puder emprestar:
  - **Do irmão esquerdo:** a chave separadora de `x` desce para o início de `c` e a última chave do irmão esquerdo sobe para `x` (se não forem folhas, o último filho do irmão esquerdo vira o primeiro filho de `c`).
  - **Do irmão direito:** a chave separadora de `x` desce para o final de `c` e a primeira chave do irmão direito sobe para `x` (se não forem folhas, o primeiro filho do irmão direito vira o último filho de `c`).
* **Próximo passo:** Ponteiro `x` desce para `c` (agora com `t` chaves) e recomeça.

### Caso 3b - `k` não está em `x` (nó interno), `c` tem `t - 1` chaves e seus irmãos imediatos também têm `t - 1` chaves
* **O que fazer:** Faça a fusão (**Merge**) de `c` com o **irmão direito** — ou com o **irmão esquerdo**, apenas se `c` for o último filho de `x` — descendo a chave separadora de `x` para o meio dos dois (se não forem folhas, mantenha os filhos do nó esquerdo seguidos dos filhos do nó direito).
* **Próximo passo:** Ponteiro `x` desce para o nó recém-fundido (agora com `2t - 1` chaves) e recomeça.
