#!/usr/bin/env python3
"""Content/Ours/Data/Curl32.bin: a swirling field for the fireflies' trails: 32 x 32 x 32 directions as signed bytes, repeating at its edges.
The curl of a smooth random field, so dots drift in loops and never gather in one place."""
import os,numpy as np
P=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); N=32; r=np.random.default_rng(26); k=np.fft.fftfreq(N)*N; KZ,KY,KX=np.meshgrid(k,k,k,indexing='ij'); K2=KX**2+KY**2+KZ**2
A=[np.fft.fftn(r.standard_normal((N,N,N)))*np.exp(-K2/18)*(K2>0) for _ in range(3)]; d=lambda f,K:np.fft.ifftn(1j*K*f).real
V=np.stack([d(A[2],KY)-d(A[1],KZ),d(A[0],KZ)-d(A[2],KX),d(A[1],KX)-d(A[0],KY)],-1); V*=73/V.std(); np.clip(np.rint(V),-127,127).astype(np.int8).tofile(P+'/Content/Ours/Data/Curl32.bin')
