"""Prova do auto_rig.py: tira o esqueleto de corpos em que ele é conhecido, refaz pela forma e mede a diferença.

    testar_auto_rig.py

Corpos: homem e mulher do MakeHuman (magro, médio e pesado), em T e em A, virados para qualquer lado; e o corpo escaneado do protagonista
(Renderpeople, com roupa), que não veio do MakeHuman. Mede o erro de cada junta e, andando, o quanto a pele se afasta da pele original.
"""
import os

import numpy as np

import _comum as C

# metros: pior junta de braço e perna; média da pele durante o andar; parte da pele que vem só dos pesos (mesmas juntas nos dois)
LIMITE_JUNTA, LIMITE_PELE, LIMITE_PESOS = 0.06, 0.03, 0.01
# O escaneado foi montado por outro artista, que põe coluna, quadril e joelho em outros pontos do corpo. A diferença de pele herda isso e
# cresce com o balanço do clipe (2,5 cm no andar antigo, 3,0 cm no da CMU). Por isso o limite é maior; o dos pesos é o mesmo de todos.
LIMITE_JUNTA_ALHEIO, LIMITE_PELE_ALHEIO = 0.08, 0.035


def pose(V, W, J, D):
    """Pele linear: D (19,3,3) rotações no mundo em relação ao repouso J."""
    import humano as H
    p = np.zeros((19, 3))
    out = np.zeros_like(V)
    for i in range(19):
        a = H.PAI[i]
        p[i] = J[i] if a < 0 else p[a] + D[a] @ (J[i] - J[a])
        out += W[:, i:i + 1] * ((V - J[i]) @ D[i].T + p[i])
    return out, p


def corpos():
    """(nome, V, F, W, J, fem) com os pés em y = 0."""
    import andre
    import humano as H
    for fem, nome, k in ((False, 'homem médio', {}), (False, 'homem pesado', dict(peso=0.95, musculo=0.4, idade=0.6)), (False, 'homem magro', dict(peso=0.1, musculo=0.3)),
                         (True, 'mulher média', {}), (True, 'mulher pesada', dict(peso=0.9, idade=0.5)), (True, 'mulher magra', dict(peso=0.1))):
        X, W = H.corpo(fem, **k)
        J, P = H.esqueleto(fem)
        F = np.array([[q[a][0], q[b][0], q[c][0]] for q in H.base()[2]['body'] for a, b, c in ((0, 1, 2), (0, 2, 3))[:len(q) - 2]])
        usa = np.unique(F)
        novo = np.full(len(X), -1)
        novo[usa] = range(len(usa))
        for angulo, forma in ((0, 'T'), (60, 'A')):
            D = np.tile(np.eye(3), (19, 1, 1))
            for b, s in ((6, 1), (10, -1)):
                r = np.radians(angulo)
                D[b:b + 3] = H.alinha(J[b + 1] - J[b], np.array([s * np.cos(r), -np.sin(r), 0]))
            V, p = pose(X[usa], W[usa], J, D)
            yield f'{nome} em {forma}', V, novo[F], W[usa], p, fem
    V, _, _, F, W, pos = andre.ler()
    J = np.array([pos(k) for k in ('hip_', 'spine_01', 'spine_02', 'neck', 'head_0', 'shoulder_l', 'upperarm_l', 'lowerarm_l', 'hand_l', 'shoulder_r', 'upperarm_r', 'lowerarm_r', 'hand_r',
                                   'upperleg_l', 'lowerleg_l', 'foot_l', 'upperleg_r', 'lowerleg_r', 'foot_r')])
    Q = andre.eixos(J)
    yield 'corpo escaneado', V @ Q.T / 100, F, W, J @ Q.T / 100, False  # o arquivo está em centímetros


def main(_a):
    import _glb as G
    import _medidas as M
    import auto_rig as A
    import humano as H
    from pessoas import _quat_m
    nomes = {'ombros': (6, 10), 'cotovelos': (7, 11), 'pulsos': (8, 12), 'quadris': (13, 16), 'joelhos': (14, 17), 'tornozelos': (15, 18), 'tronco': (0, 1, 2, 3, 4)}
    ruim = 0
    print(f'{"corpo":24s} ' + ' '.join(f'{n:>10s}' for n in nomes) + '   pele  pesos (cm)')
    for k, (nome, V, F, W, J, fem) in enumerate(corpos()):
        gira = H.rot(np.array([0, 1.0, 0]), [0, np.pi / 2, np.pi, -np.pi / 2][k % 4])  # entra virado para qualquer lado
        X = V @ gira.T
        R = M.endireita(X)
        virou = np.abs(R @ gira - np.eye(3)).max() < 0.01
        V = X @ R.T
        chao = np.array([0, V[:, 1].min(), 0])
        V, J = V - chao, J - chao
        C.limpa()
        J2, P2, casca = A.analisa(V, F, fem)
        W2 = A.leva(casca, A.pesos_calor(casca, A.esqueleto(J2, P2), H.OSSOS)[0], V)
        erro = np.linalg.norm(J2 - J, axis=1)
        # anda nos dois esqueletos e compara a pele
        ts, rots, _ = G.ler_anim(os.path.join(C.PESSOAS, f'anim_{"m" if fem else "h"}.glb'))['andar']
        J0, _ = H.esqueleto(fem)
        pele, pesos = [], []
        for q in range(0, len(ts), max(1, len(ts) // 6)):
            D = np.zeros((19, 3, 3))
            for i in range(19):
                m = _quat_m(rots[q, i] / np.linalg.norm(rots[q, i]))
                D[i] = m if H.PAI[i] < 0 else D[H.PAI[i]] @ m
            for b in (6, 10):  # as animações partem do braço a 45 graus
                for i in (b, b + 1):
                    D[i] = D[i] @ H.alinha(J[i + 1] - J[i], J0[i + 1] - J0[i])
                D[b + 2] = D[b + 2] @ H.alinha(J[b + 2] - J[b + 1], J0[b + 2] - J0[b + 1])
            a, b = pose(V, W, J, D)[0], pose(V, W2, J2, D)[0]
            pele.append(np.linalg.norm(a - b, axis=1).mean())
            pesos.append(np.linalg.norm(pose(V, W, J2, D)[0] - b, axis=1).mean())
        membros = max(erro[i] for n in list(nomes)[:6] for i in nomes[n])
        lj, lp = (LIMITE_JUNTA_ALHEIO, LIMITE_PELE_ALHEIO) if nome == 'corpo escaneado' else (LIMITE_JUNTA, LIMITE_PELE)
        ok = virou and membros < lj and np.mean(pele) < lp and np.mean(pesos) < LIMITE_PESOS
        ruim += not ok
        print(f'{nome:24s} ' + ' '.join(f'{max(erro[list(v)]) * 100:8.1f}cm' for v in nomes.values()) + f'   {np.mean(pele) * 100:5.2f}  {np.mean(pesos) * 100:5.2f}   ' + ('ok' if ok else 'REPROVADO' + ('' if virou else ' (frente errada)')))
    return 1 if ruim else 0


if __name__ == '__main__':
    C.rodar(main)
