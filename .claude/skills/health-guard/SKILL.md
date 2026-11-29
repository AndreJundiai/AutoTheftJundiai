---
name: health-guard
description: Previne travamentos, estouro de memória e lentidão no Claude Code otimizando o uso de ferramentas e contexto.
---

# Diretrizes de Estabilidade e Prevenção de Travamentos

Sempre que executar tarefas longas, leitura de arquivos ou comandos no terminal, siga rigorosamente estas regras:

1. **Limite de Leitura:** Nunca leia arquivos gigantes ou logs inteiros de uma vez. Use `head`, `tail` ou filtros de linha para evitar estourar a janela de contexto.
2. **Proteção contra Loops:** Se um comando de terminal ou teste falhar 2 vezes seguidas pelo mesmo motivo, pare imediatamente e peça orientação ao usuário em vez de tentar novamente.
3. **Timeouts:** Ao rodar servidores locais, watchers (`npm run dev`, `jest --watch`) ou processos bloqueantes, sempre execute em background ou com timeout explícito para não congelar o terminal.
4. **Higiene de Contexto:** Se notar que a tarefa envolveu mais de 10 leituras de arquivos ou erros extensos, avise o usuário para rodar `/compact` antes de prosseguir.
5. **Busca Otimizada (Windows) E LINUX:** Prefira as ferramentas nativas `Glob` e `Grep` em vez de comandos bash `find` ou `grep`, que causam lentidão em ambientes Windows/Git Bash.
