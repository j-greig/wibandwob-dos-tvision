// SPDX-License-Identifier: MIT
pragma solidity ^0.8.28;

/// A house of twelve rooms (docs/house.md). NOT AUDITED, NOT DEPLOYED: written to be read by a desk on a local chain.
///
/// The chain keeps two things: how many rooms are lit, and four bytes for each. What the bytes mean is contracts/house.json,
/// and what the house does with them is worked out by whoever looks (app/house.cpp). Rooms are sold in order, each for twice
/// the one before: with n rooms lit or dark there are 2^n houses, so each one doubles the house as well.
contract House {
    string public constant name = "The House";
    string public constant symbol = "ROOM";
    uint8 public constant ROOMS = 12;

    struct Kept { address holder; bytes4 state; }              // one slot

    event Transfer(address indexed from, address indexed to, uint256 indexed tokenId);
    event Approval(address indexed owner, address indexed approved, uint256 indexed tokenId);
    event ApprovalForAll(address indexed owner, address indexed operator, bool approved);
    /// The one event of its own: a room is another way now.
    event Room(uint256 indexed room, bytes4 state);

    address public immutable keeper;                           // who may take what was paid
    uint256 public immutable first;                            // the price of room 1
    string public base;                                        // tokenURI is this and the room's number
    uint8 public lit;

    mapping(uint256 => Kept) private kept;
    mapping(address => uint256) public balanceOf;
    mapping(uint256 => address) public getApproved;
    mapping(address => mapping(address => bool)) public isApprovedForAll;

    error NotSoldYet();
    error NotYours();
    error WrongPrice(uint256 price);
    error NoRoomLeft();
    error BadReceiver();

    constructor(uint256 price, string memory uri) {
        require(price > 0 && price < 2 ** 128);
        keeper = msg.sender;
        first = price;
        base = uri;
    }

    // ---- the house ----

    function price() public view returns (uint256) {
        if (lit == ROOMS) revert NoRoomLeft();
        return first << lit;
    }

    /// The next room, to whoever pays for it exactly. `room` is the one they mean, so somebody who was a moment late does not
    /// get the next for another price.
    function light(uint256 room) external payable {
        if (lit == ROOMS || room != uint256(lit) + 1) revert NoRoomLeft();
        if (msg.value != price()) revert WrongPrice(price());
        lit = uint8(room);
        kept[room].holder = msg.sender;
        balanceOf[msg.sender] += 1;
        emit Transfer(address(0), msg.sender, room);
    }

    /// Lamp, door, wall, table, and calling her: the holder's to say.
    function set(uint256 room, bytes4 state) external {
        if (!mayUse(msg.sender, room)) revert NotYours();
        kept[room].state = state;
        emit Room(room, state);
    }

    /// Everything a desk needs, in one call.
    function house() external view returns (uint8 rooms, bytes4[12] memory states) {
        rooms = lit;
        for (uint256 i = 0; i < rooms; i++) states[i] = kept[i + 1].state;
    }

    function take() external {
        if (msg.sender != keeper) revert NotYours();
        (bool ok,) = keeper.call{value: address(this).balance}("");
        require(ok);
    }

    // ---- a room as an ERC-721 token ----

    function ownerOf(uint256 room) public view returns (address holder) {
        holder = kept[room].holder;
        if (holder == address(0)) revert NotSoldYet();
    }

    function mayUse(address who, uint256 room) public view returns (bool) {
        address holder = ownerOf(room);
        return who == holder || who == getApproved[room] || isApprovedForAll[holder][who];
    }

    function approve(address who, uint256 room) external {
        address holder = ownerOf(room);
        if (msg.sender != holder && !isApprovedForAll[holder][msg.sender]) revert NotYours();
        getApproved[room] = who;
        emit Approval(holder, who, room);
    }

    function setApprovalForAll(address who, bool yes) external {
        isApprovedForAll[msg.sender][who] = yes;
        emit ApprovalForAll(msg.sender, who, yes);
    }

    function transferFrom(address from, address to, uint256 room) public {
        if (!mayUse(msg.sender, room) || kept[room].holder != from) revert NotYours();
        if (to == address(0)) revert BadReceiver();
        delete getApproved[room];
        balanceOf[from] -= 1;
        balanceOf[to] += 1;
        kept[room].holder = to;                                // the four bytes go with the room
        emit Transfer(from, to, room);
    }

    function safeTransferFrom(address from, address to, uint256 room) external { safeTransferFrom(from, to, room, ""); }
    function safeTransferFrom(address from, address to, uint256 room, bytes memory data) public {
        transferFrom(from, to, room);
        if (to.code.length > 0 && Receiver(to).onERC721Received(msg.sender, from, room, data) != Receiver.onERC721Received.selector) revert BadReceiver();
    }

    function tokenURI(uint256 room) external view returns (string memory) {
        ownerOf(room);
        return string.concat(base, room < 10 ? "" : "1", string(abi.encodePacked(bytes1(uint8(48 + room % 10)))));
    }

    function supportsInterface(bytes4 id) external pure returns (bool) {
        return id == 0x01ffc9a7 || id == 0x80ac58cd || id == 0x5b5e139f;
    }
}

interface Receiver {
    function onERC721Received(address operator, address from, uint256 tokenId, bytes calldata data) external returns (bytes4);
}
