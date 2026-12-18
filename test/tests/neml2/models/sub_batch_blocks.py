# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

"""NEML2 model for the tests of block-diagonal derivatives of sub-batched variables."""

from __future__ import annotations

from neml2 import allow_einsum
from neml2.factory import register_neml2_object
from neml2.models.chain_rule import ChainRuleDict
from neml2.models.model import Model
from neml2.schema import HitSchema, input, output, parameter
from neml2.types import R2, Scalar, Vec, inner, rotate


@register_neml2_object("SiteVectorModel")
class SiteVectorModel(Model):
    """
    p = w D u and m = w u . (D u), for a vector u, a scalar w and a tensor D.

    With one u and one D per site, dp/du = w D is a 3 x 3 block per site, not symmetric unless D is,
    dp/dw = D u is a 3 x 1 block and dm/du = w (D + D^T) u a 1 x 3 block.
    """

    hit = HitSchema(
        input("u", Vec, "Vector"),
        input("w", Scalar, "Scalar factor"),
        output("p", Vec, "w D u"),
        output("m", Scalar, "w u . (D u)"),
        parameter("D", R2, "Tensor"),
    )
    def forward(self, u: Vec, w: Scalar, *params, v: ChainRuleDict | None = None):  # type: ignore[override]
        """Return p and m, and their chain-rule pushforwards when v is provided."""
        D = self._get_param("D", params, R2)

        def apply_D(x: Vec) -> Vec:
            # rotate() is a plain matrix-vector product, so D need not be a rotation
            return rotate(x, D)

        with allow_einsum(reason="matrix-vector product of a test model"):
            Du = apply_D(u)
            p = w * Du
            m = w * inner(u, Du)
            if v is None:
                return p, m
            p_actions = {"u": lambda V: w * apply_D(V), "w": lambda V: V * Du}
            m_actions = {
                "u": lambda V: w * (inner(V, Du) + inner(u, apply_D(V))),
                "w": lambda V: V * inner(u, Du),
            }
            v_p = self.apply_chain_rule(v, "p", p_actions, output=p)
            v_m = self.apply_chain_rule(v, "m", m_actions, output=m)
        return p, m, {**v_p, **v_m}
