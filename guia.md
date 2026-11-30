# Inserção 

## Passo 0: Garanta que a raiz não esteja cheia antes de descer (`2t - 1` chaves):
- Se a árvore estiver vazia, aloque uma raiz folha, insira a chave e encerre.
- Se a raiz estiver cheia (`2t - 1` chaves), crie uma nova raiz interna, faça a raiz antiga virar o filho `0` dela e aplique um **Split** nesse filho antes de começar a descer.
- Seja `x` o nó atual (sempre garantido como não-cheio) e `k` a chave a ser inserida. Desça até encontrar a folha apropriada:

### Caso 1 - `x` é uma folha
* **O que fazer:** Desloque as chaves maiores que `k` para a direita e insira `k` em ordem crescente.
* **Próximo passo:** Encerre aqui.

### Caso 2 - `x` é um nó interno e o filho alvo está não-cheio (`< 2t - 1` chaves)
* **O que fazer:** Apenas avance para esse filho.
* **Próximo passo:** Ponteiro `x` desce para o filho escolhido e recomeça.

### Caso 3 - `x` é um nó interno e o filho alvo está cheio (`2t - 1` chaves)
* **O que fazer:** Divida (**Split**) o filho cheio em dois nós de `t - 1` chaves, suba a chave mediana para `x` e conecte o novo nó direito como filho adjacente em `x`.
* **Próximo passo:** Compare `k` com a mediana que acabou de subir para decidir entre o filho esquerdo (`<=`) ou direito (`>`), desça `x` para ele e recomeça.

---

# Remoção 

## Passo 0: Desça garantindo que todo nó visitado (exceto a raiz) tenha pelo menos `t` chaves:
- Seja `x` o nó atual e `k` a chave a ser removida.
- Ao final de toda remoção, se a raiz ficar com `0` chaves: se for folha, a árvore fica vazia; se for nó interno, seu filho `0` vira a nova raiz (a altura da árvore diminui em 1).

### Caso 1 - `k` está em `x` e `x` é uma folha
* **O que fazer:** Remova `k` diretamente de `x` e desloque as chaves seguintes para a esquerda.
* **Próximo passo:** Encerre aqui (verificando se a raiz ficou vazia).

### Caso 2a - `k` está em `x` (nó interno) e o filho esquerdo tem `>= t` chaves
* **O que fazer:** Encontre o predecessor `pred` (maior chave da subárvore esquerda) e substitua `k` por `pred` em `x`.
* **Próximo passo:** Desça recursivamente no filho esquerdo para remover `pred`.

### Caso 2b - `k` está em `x` (nó interno) e o filho direito tem `>= t` chaves
* **O que fazer:** Encontre o sucessor `succ` (menor chave da subárvore direita) e substitua `k` por `succ` em `x`.
* **Próximo passo:** Desça recursivamente no filho direito para remover `succ`.

### Caso 2c - `k` está em `x` (nó interno) e ambos os filhos adjacentes têm `t - 1` chaves
* **O que fazer:** Faça a fusão (**Merge**) do filho esquerdo, da própria chave `k` (que desce de `x`) e do filho direito em um único nó de `2t - 1` chaves.
* **Próximo passo:** Desça recursivamente nesse nó fundido para remover `k`.

### Caso 3a - `k` não está em `x` e o filho alvo tem `t - 1` chaves, mas um irmão imediato tem `>= t` chaves
* **O que fazer:** Peça emprestado (**Borrow**) ao irmão farto: a chave separadora de `x` desce para o filho alvo, e a chave extrema do irmão (maior do esquerdo ou menor do direito) sobe para ocupar o lugar dela em `x` (transferindo também o filho correspondente, se não forem folhas).
* **Próximo passo:** Desça recursivamente para o filho alvo (agora com `t` chaves) para remover `k`.

### Caso 3b - `k` não está em `x`, o filho alvo tem `t - 1` chaves e os irmãos imediatos também têm `t - 1` chaves
* **O que fazer:** Faça a fusão (**Merge**) do filho alvo com um irmão adjacente (direito ou esquerdo) puxando a chave separadora de `x` para o meio deles.
* **Próximo passo:** Desça recursivamente nesse nó recém-fundido (agora com `2t - 1` chaves) para remover `k`.
```[cite: 1, 2]
