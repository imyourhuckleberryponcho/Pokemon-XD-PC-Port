static int PortDeferRgb(HSD_TExp* node, const HSD_TExpRes* res)
{
    HSD_TETev* t = &node->tev;
    if (!t->c_ref || t->a_ref || !IsThroughColor(node) ||
        t->c_in[3].type != HSD_TE_CNST || t->c_in[3].exp->cnst.comp != HSD_TE_RGB ||
        t->c_in[3].exp->cnst.reg != HSD_TE_UNDEF)
        return 0;
    for (int r = 0; r < 8; ++r)
        if (!res->reg[r].color)
            return 0;
    return 1;
}

static int PortBindRgb(HSD_TExp* node, HSD_TExp** order, int count,
                       HSD_TExp* expressions, HSD_TExpRes res)
{
    int i;
    for (i = count - 1; i >= 0 && order[i] != node; --i) {}
    if (i < 0)
        return 0;
    for (int r = 4; r < 7; ++r)
        res.reg[r].color = 0;
    for (HSD_TExp* p = expressions; p; p = p->comm.next) {
        if (p->type == HSD_TE_CNST && p->cnst.comp == HSD_TE_RGB &&
            p->cnst.reg >= 4 && p->cnst.reg < 7)
            res.reg[p->cnst.reg].color = 3;
    }
    for (int j = count - 1; j > i; --j) {
        int dst = order[j]->tev.c_dst;
        if (dst < 3)
            res.reg[dst + 4].color = 3;
    }
    return TExpAssignReg(node, &res);
}
