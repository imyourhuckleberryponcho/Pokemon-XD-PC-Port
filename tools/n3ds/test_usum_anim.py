"""Segment scale compensation (gf_pose.Skeleton.ssc_to_plain): a stretched chain keeps its size.  python -I tools/n3ds/test_usum_anim.py"""
import os, sys, unittest
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gf_pose


def chain(flags):
    bones = [dict(name='b%d' % i, parent='b%d' % (i - 1) if i else 'b0', flags=flags[i], scale=(1, 1, 1), rot=(0, 0, 0), pos=(0, 0, 0 if i == 0 else 1)) for i in range(4)]
    return gf_pose.Skeleton(bones)


class Ssc(unittest.TestCase):
    def test_stretch_does_not_compound(self):
        sk = chain([0, 1, 1, 1])
        s = np.ones((4, 3)); r = np.zeros((4, 3)); t = sk.raw_t.copy()
        s[1:] = (3.0, 1.0, 1.0)
        s2, r2, t2 = sk.ssc_to_plain(s, r, t)
        W = sk.world(s2, r2, t2)

        self.assertAlmostEqual(np.linalg.norm(W[3][:3, 0]), 3.0, places=5)
        plain = sk.world(s, r, t)
        self.assertAlmostEqual(np.linalg.norm(plain[3][:3, 0]), 27.0, places=5)

    def test_unit_scales_unchanged(self):
        sk = chain([0, 1, 1, 1])
        s = np.ones((4, 3)); r = np.full((4, 3), 0.2); t = sk.raw_t.copy()
        s2, r2, t2 = sk.ssc_to_plain(s, r, t)
        self.assertTrue(np.array_equal(s2, s) and np.array_equal(r2, r) and np.array_equal(t2, t))

    def test_flag_zero_inherits(self):
        sk = chain([0, 0, 0, 0])
        s = np.ones((4, 3)); s[1] = 2.0
        s2, _, _ = sk.ssc_to_plain(s, np.zeros((4, 3)), sk.raw_t.copy())
        self.assertTrue(np.array_equal(s2, s))


def ribbon(n=6):
    bones = [dict(name='r%d' % i, parent='r%d' % (i - 1) if i else 'r0', flags=0 if i == 0 else 1, scale=(1, 1, 1), rot=(0, 0, 0), pos=(10.0 if i else 0.0, 0, 0)) for i in range(n)]
    return gf_pose.Skeleton(bones)


def exact_world(sk, s, r, t):
    """The compensated skeleton's own worlds: a compensating bone's frame is its parent's frame without scale, its offset is scaled by the parent's scale."""
    n = len(sk.names)
    W = np.empty((n, 4, 4))
    for i in range(n):
        L = np.eye(4); L[:3, :3] = gf_pose.rot_mat(*r[i]) * s[i][None, :]; L[:3, 3] = t[i]
        p = sk.parent[i]
        if p < 0:
            W[i] = L
        elif sk.ssc[i]:
            Lt = np.eye(4); Lt[:3, 3] = s[p] * t[i]
            Lr = np.eye(4); Lr[:3, :3] = L[:3, :3]
            W[i] = W[p] @ np.diag([1 / s[p][0], 1 / s[p][1], 1 / s[p][2], 1.0]) @ Lt @ Lr
        else:
            W[i] = W[p] @ L
    return W


class Ribbon(unittest.TestCase):
    """0.2.25: a ribbon whose bones are 0.68 along their length (Sylveon) turned the plain hierarchy's frames into sheared ones: skin matrices stretched up to
    8 times and the model's lowest point jumped (the grounding lifted the Pokemon). Now the chain keeps its length and stays within a few percent."""

    def test_swinging_ribbon_does_not_stretch(self):
        sk = ribbon()
        n = len(sk.names)
        s = np.ones((n, 3)); s[1:n - 1] = (0.68, 1.0, 1.0)
        t = sk.raw_t.copy()
        bind_s, bind_r, bind_t = sk.bind_s, sk.bind_r, sk.bind_t
        worst, worst_tip = 0.0, 0.0
        for k in range(24):
            r = np.zeros((n, 3))
            r[1:, 2] = 0.55 * np.sin(k / 24.0 * 2 * np.pi + np.arange(1, n) * 0.7)
            r[1:, 1] = 0.4 * np.cos(k / 24.0 * 2 * np.pi + np.arange(1, n) * 0.5)
            s2, r2, t2 = sk.ssc_to_plain(s, r, t)
            Wp = sk.world(s2, r2, t2)
            We = exact_world(sk, s, r, t)
            Web = exact_world(sk, np.ones((n, 3)), np.zeros((n, 3)), t)
            for i in range(1, n):
                skin = Wp[i] @ sk.inv_bind[i]
                sv = np.linalg.svd(skin[:3, :3], compute_uv=False)
                worst = max(worst, sv[0], 1.0 / max(sv[2], 1e-6))
            worst_tip = max(worst_tip, np.linalg.norm(Wp[n - 1][:3, 3] - We[n - 1][:3, 3]))
        self.assertLess(worst, 1.6)
        self.assertLess(worst_tip, 0.5)

    def test_leaf_and_uniform_bones_keep_their_scale(self):
        sk = ribbon(3)
        s = np.ones((3, 3)); s[2] = (0.5, 1.0, 1.0)
        s2, _, _ = sk.ssc_to_plain(s, np.zeros((3, 3)), sk.raw_t.copy())
        self.assertTrue(np.allclose(s2[2], (0.5, 1.0, 1.0)))


if __name__ == '__main__':
    unittest.main()
